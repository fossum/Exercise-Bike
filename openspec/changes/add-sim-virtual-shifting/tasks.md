# Tasks

## 1. Virtual Shifting Offset in FitnessBLE

- [ ] 1.1 Add `_lastBaseSimLevel`, `_simLevelOffset`, `getSimLevelOffset()`, and `onPhysicalResistanceChanged(int newLevel)` to `FitnessSession` and `FitnessBLE` in `include/fitness_ble.h` and `src/fitness_ble.cpp`, applying `_simLevelOffset` in `kOpSetIndoorBikeSim` (`0x11`), emitting `Target Resistance Level Changed (0x07)` and `[FTMS] Virtual Shift ...` logs on shift, preserving ERG cancellation on physical knob turns, and resetting `_simLevelOffset` on `reset()`, owner/last disconnect, `onExternalResistanceOverride()`, `kOpReset`, `kOpSetTargetResistance`, `kOpSetTargetPower`, and `kOpStopOrPause`. Verify clean compilation with zero warnings on `native` and `esp32-c6-devkitc-1`.
- [ ] 1.2 Add native Unity unit tests in `test/test_fitness_ble/test_main.cpp` covering SIM virtual shift persistence across repeated and changing grades, clamping and immediate recalibration at `1` / `32` (no dead clicks), FTMS Status `0x07` notification on shift, `0x2AD2` / `0x2A63` resistance and wattage tracking at the shifted effective level, ERG cancellation on physical knob turns, and offset resets across FTMS Reset/Stop/mode switch/disconnect/external override. Verify all tests pass via `pio test -e native -f test_fitness_ble`.

## 2. Controller Routing

- [ ] 2.1 Update `src/main.cpp` step 5 (`if (encoder.hasChanged())`) to invoke `fitnessBle.onPhysicalResistanceChanged(level)` for `"Encoder"` changes while keeping Echelon BLE, manual serial overrides (`'f'`, `'r'`, `'s'`), OTA mode, and safety fault latches calling `fitnessBle.onExternalResistanceOverride()`. Verify `pio run -e esp32-c6-devkitc-1` compiles and links cleanly.

## 3. Integration & Hardware Verification

- [ ] 3.1 Run the full native unit test suite (`pio test -e native`) and full ESP32-C6 firmware build (`pio run -e esp32-c6-devkitc-1`) after all edits and confirm 0 failures and 0 errors.
- [ ] 3.2 Flash firmware to the ESP32-C6 and verify in Zwift Free Ride (SIM mode) that turning the physical knob shifts resistance without Zwift snapping it back, hills/descents adjust resistance relative to the chosen virtual gear, and Zwift displays resistance and watts matching the shifted level.

## Workflow follow-up

- Run `openspec sync-specs` / `openspec archive` once implementation and Zwift verification are complete.
