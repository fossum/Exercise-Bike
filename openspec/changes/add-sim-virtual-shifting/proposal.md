# Proposal

## Why

In Zwift Free Ride (FTMS Simulation `0x11` mode), Zwift transmits road grade updates every ~1–2 seconds, and turning the physical rotary encoder currently calls `fitnessBle.onExternalResistanceOverride()`, which exits Simulation mode so the next `0x11` packet immediately snaps resistance back to the raw grade-mapped level (e.g., resetting a rider from Level 13 back to Level 9). Treating physical knob adjustments during Simulation mode as a **virtual gear offset** lets the rider shift up or down naturally on top of Zwift's terrain changes while keeping the actual shifted resistance reported to Zwift and fed into the existing watt calculator.

## What Changes

- Add a **virtual gear offset** (`simLevelOffset`) in `FitnessSession` when `ControlMode::Simulation` is active:
  - Physical rotary encoder adjustments during active Simulation mode update `simLevelOffset = clamp(newLevel, 1, 32) - lastBaseSimLevel` without exiting Simulation mode, recalibrating cleanly at the `1` / `32` bounds so there are no dead clicks, and notify Zwift via FTMS Status `Target Resistance Level Changed (0x07)` on `0x2ADA`.
  - Subsequent FTMS `Set Indoor Bike Simulation Parameters (0x11)` frames apply `effectiveLevel = clamp(baseSimLevel + simLevelOffset, 1, 32)` and only fire resistance callbacks or logs when `effectiveLevel` changes or Simulation mode is newly entered.
  - Keep FTMS Indoor Bike Data (`0x2AD2` resistance, power, speed) and CPS (`0x2A63` power) driven by the actual shifted resistance level (`1..32`) without altering the existing `FitnessEstimator` watt calculator.
  - Preserve existing ERG override behavior: physical rotary encoder turns during `ControlMode::ErgPower` still cancel ERG mode and reset `simLevelOffset` to `0`.
  - Reset `simLevelOffset` to `0` on FTMS `Reset (0x01)`, `Stop/Pause (0x08)`, `Set Target Resistance (0x04)`, `Set Target Power (0x05)`, control-owner/last-client disconnect, Echelon BLE `0xB1`, serial manual override (`'f'`, `'r'`, `'s'`), OTA lockdown, and safety watchdog faults.
  - Include the active virtual gear offset (`gear=%+d`) in FTMS Simulation/Virtual Shift serial logs when non-zero.

## Capabilities

### New Capabilities
<!-- None: virtual shifting extends FTMS Simulation mode in fitness-ble -->

### Modified Capabilities
- `fitness-ble`: Add virtual gear offset handling for physical encoder adjustments during active FTMS Simulation mode while keeping Zwift resistance and wattage telemetry synced to the effective shifted level.

## Impact

- **BLE session API & implementation**: `include/fitness_ble.h` and `src/fitness_ble.cpp` (`FitnessSession` and `FitnessBLE` virtual shift handler and offset state).
- **Controller routing**: `src/main.cpp` routes physical `"Encoder"` changes to `fitnessBle.onPhysicalResistanceChanged(level)` while keeping Echelon BLE, manual serial override, OTA, and safety fault latches calling `fitnessBle.onExternalResistanceOverride()`.
- **Unit tests**: `test/test_fitness_ble/test_main.cpp` covers virtual shift persistence, clamping/recalibration at `1`/`32`, FTMS status/telemetry/power tracking at shifted levels, ERG cancellation preservation, and offset resets.
- **No changes** to `FitnessEstimator` power/speed formulas or `resistance-control` specs.
