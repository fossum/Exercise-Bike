# Design

## Context

`FitnessSession` (`include/fitness_ble.h`, `src/fitness_ble.cpp`) tracks `_controlMode` (`ManualLevel`, `ErgPower`, `Simulation`) and `_lastSimLevel`. In `src/main.cpp`, `encoder.hasChanged()` handles changes from `"Encoder"`, `"Echelon"`, and `"FTMS"`, calling `fitnessBle.onExternalResistanceOverride()` whenever `!pendingFitnessBleLevel`. That causes physical encoder turns to cancel `Simulation` mode, so Zwift's next `0x11` Simulation frame ~1.5 s later overwrites the user's resistance back to the raw grade-mapped level. See `proposal.md` for motivation.

## Goals / Non-Goals

**Goals:**
- Preserve `ControlMode::Simulation` across physical rotary encoder turns by maintaining a virtual gear offset (`_simLevelOffset`) relative to `_lastBaseSimLevel`.
- Keep Zwift's displayed resistance (`0x2AD2`, `0x2ADA`) and estimated wattage/speed (`0x2AD2`, `0x2A63`) 100% consistent with the shifted effective level without altering `FitnessEstimator`.
- Keep physical encoder turns in `ErgPower` mode cancelling ERG as before, and keep Echelon BLE, manual serial overrides, OTA, and safety fault latches clearing Simulation mode and resetting the offset.

**Non-Goals:**
- Modifying `FitnessEstimator::estimatePowerW` or `estimateSpeedCentiKmh`.
- Adding Zwift Play / Zwift Click BLE virtual shifting GATT protocols (shifting uses the bike's existing rotary encoder).
- Persisting the virtual gear offset across reboots or BLE disconnects.

## Decisions

### 1. Track `_lastBaseSimLevel` and `_simLevelOffset` inside `FitnessSession`
- **Decision:** Add private fields `int _lastBaseSimLevel = -1;` and `int _simLevelOffset = 0;` (plus `int getSimLevelOffset() const` and `void onPhysicalResistanceChanged(int newLevel)`) to `FitnessSession`, and forward `onPhysicalResistanceChanged(int newLevel)` through `FitnessBLE`.
- **On `kOpSetIndoorBikeSim` (`0x11`):**
  1. Compute `int baseLevel = _estimator.mapSimulationToLevel(windSpeed, grade, crr, cw);`.
  2. Compute `int effectiveLevel = FitnessProtocol::clampResistance(baseLevel + _simLevelOffset);`.
  3. Compute `bool shouldNotifyLevel = (_controlMode != ControlMode::Simulation) || (effectiveLevel != _lastSimLevel);`.
  4. Update `_controlMode = ControlMode::Simulation; _ergTargetPowerW = 0; _lastBaseSimLevel = baseLevel; _lastSimLevel = effectiveLevel;`.
  5. Invoke `_resCallback(effectiveLevel)` and emit log (including `gear=%+d` when `_simLevelOffset != 0`) only when `shouldNotifyLevel` is true.
  6. Always indicate `kResSuccess` and notify `kStatusSimParamsChanged`.
- **Rationale:** Keeping offset state inside `FitnessSession` makes it directly unit-testable under `pio test -e native` alongside existing FTMS Simulation/ERG tests.
- **Alternatives considered:** Storing the offset in `src/main.cpp` (rejected: splits FTMS Simulation state across `main.cpp` and `FitnessSession`, making native unit testing impossible).

### 2. Separate `onPhysicalResistanceChanged(int newLevel)` from `onExternalResistanceOverride()`
- **Decision:**
  - `onPhysicalResistanceChanged(int newLevel)`:
    - If `_controlMode == ControlMode::Simulation && _lastBaseSimLevel >= FitnessProtocol::kMinResistance`:
      - `int clamped = FitnessProtocol::clampResistance(newLevel);`
      - `_simLevelOffset = clamped - _lastBaseSimLevel;`
      - `_lastSimLevel = clamped;`
      - Notify `Target Resistance Level Changed (0x07)` (`clamped * 10` tenths) via `sendFtmsStatus(...)`.
      - Log `[FTMS] Virtual Shift (base=%d, gear=%+d) -> Level %d`.
    - Else (`ErgPower` or `ManualLevel`): call `onExternalResistanceOverride()`.
  - `onExternalResistanceOverride()` resets `_controlMode = ManualLevel`, `_ergTargetPowerW = 0`, `_lastSimLevel = -1`, `_lastBaseSimLevel = -1`, `_simLevelOffset = 0`.
  - Also reset `_lastBaseSimLevel = -1; _simLevelOffset = 0;` in `reset()`, `onClientDisconnect()` (when control is lost), and `handleControlPointWrite` for `kOpReset`, `kOpSetTargetResistance`, `kOpSetTargetPower`, and `kOpStopOrPause`.
- **Rationale:** Computing `_simLevelOffset = clamped - _lastBaseSimLevel` automatically recalibrates at `1` / `32` bounds (avoiding dead clicks if the rider tries to shift above 32 or below 1), while non-encoder overrides (`Echelon`, manual serial, OTA, safety fault) cleanly exit Simulation and clear the gear offset.

### 3. Routing in `src/main.cpp`
- **Decision:** In `src/main.cpp` step 5 (`if (encoder.hasChanged())`), when `!pendingFitnessBleLevel`:
  - Read `int level = encoder.getLevel();` first.
  - If `strcmp(src, "Encoder") == 0`: call `fitnessBle.onPhysicalResistanceChanged(level);`.
  - Otherwise (e.g., `"Echelon"`): call `fitnessBle.onExternalResistanceOverride();` (which is also called immediately in the `bikeBle` callback).
- **Rationale:** Cleanly distinguishes physical rider gear shifts from Echelon BLE / manual / OTA overrides without altering `encoder.getLevel()` or motor control.

### 4. Preserving Zwift resistance & watt tracking
- **Decision:** Leave `FitnessEstimator` unchanged. Because `encoder.getLevel()` holds `effectiveLevel` and `src/main.cpp` passes `reportedLevel = encoder.getLevel()` into `fitnessBle.update(...)`, `FitnessSession::tick()` automatically encodes the shifted level into FTMS Indoor Bike Data (`0x2AD2`) and computes watts (`estimatePowerW`) and virtual speed (`estimateSpeedCentiKmh`) from that shifted resistance level for both `0x2AD2` and CPS (`0x2A63`).

## Risks / Trade-offs

- **Status notification burst on fast knob turns:** Every encoder click while in Simulation mode sends a `0x2ADA` `Target Resistance Level Changed` notification → *Mitigation:* `0x2ADA` uses non-blocking `notify()` (no indication wait) and rate is naturally bounded by physical detent turns and the `10 ms` loop.
- **Unexpected gear offset carried across workouts:** If a rider leaves ERG or pauses and returns to Free Ride → *Mitigation:* Offset resets to `0` on ERG, Target Resistance, Reset, Stop/Pause, disconnect, Echelon override, manual serial override, and OTA.
