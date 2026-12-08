# Tasks

## 1. Firmware Screen Power Driver (`ScreenPower`) & Pin Assignment

- [x] 1.1 Add `constexpr int SCREEN_PWR_PIN = 18;` to `include/pins.h` (with note that `-1` disables writes when unwired) and document `GPIO 18` (`SCREEN_PWR_PIN`) and `J4` in `docs/pinouts.md`; verify `include/pins.h` matches `docs/pinouts.md` with no conflict against `GPIO 8`, `12`, `13`, `9`, `15`, `16`, `17`, or `10`.
- [x] 1.2 Implement the platform-independent `ScreenPower` controller in `include/screen_power.h` and `src/screen_power.cpp` supporting `ScreenPowerConfig` (`pin`, `activeHigh = true`, `standbyTimeoutMs = 600000`), `ScreenPowerInputs` (`activityDetected`, `otaActive`), `begin()`, `update()`, `notifyActivity()`, redundant digital-write suppression, `0`-timeout always-on mode, wraparound-safe 32-bit timing, unwired `-1` no-op mode, and injectable `PinModeFn`/`DigitalWriteFn` callbacks; verify compilation under `[env:native]` with zero `-Wall -Wextra` warnings.
- [x] 1.3 Add native Unity unit tests in `test/test_screen_power/test_screen_power.cpp` covering active-high/active-low boot initialization, unwired (`-1`) safety, redundant-write suppression, staying powered past `FrameLed`'s `60 s` timeout, shutting off at `600000 ms`, `0`-timeout always-on behavior, wake triggers via `notifyActivity()`/`activityDetected`/`otaActive`, and `0xFFFFF000 -> 0x00001000` 32-bit clock rollover; verify with `pio test -e native -f test_screen_power`.

## 2. Main Controller Loop Integration

- [x] 2.1 Integrate `ScreenPower` into `src/main.cpp`: initialize `screenPower.begin(millis())` in `setup()`, share all activity/wake triggers with `FrameLed` (BLE connect/disconnect, Echelon/Fitness BLE resistance commands, Echelon `0x71` LED commands, rotary encoder changes, serial manual overrides `'f'`/`'r'`/`'s'`, crank cadence `rpm > 0`, active Echelon streaming, and active Wi-Fi OTA including the OTA early-return loop and `onOtaProgress` hook); verify firmware builds cleanly with `pio run -e esp32-c6-devkitc-1`.

## 3. Main Controller Carrier PCB Hardware, BOM & Documentation

- [x] 3.1 Update `hardware/echelon_ex5s_controller/Project_Footprints.pretty/` to reassign `ESP32-C6-DevKitC-1.kicad_mod` `pad "MP14"` (`x = +11.43, y = +3.81`, header `J3` Pin 10) to pin `13` for `GPIO 18` and ensure footprints exist for `J4` (1×2 `2.54 mm` vertical JST-compatible header), `Q1` (`SO-8`), `Q2` (`SOT-23-3`), `R4`–`R7` and `C12` (`0805`), and `D3` (`DO-41` TH); verify every footprint parses cleanly and pad coordinates match component datasheets.
- [x] 3.2 Update `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch` to expose `GPIO18_SCRN` (`SCREEN_PWR`) on `U1` and wire the high-side load switch (`Q1` `SI4435DDY-T1-GE3`, `Q2` `BSS138-7-F`, `R4` `100 kΩ`, `R5` `22 kΩ`, `R6` `1 kΩ`, `R7` `100 kΩ`, `C12` `100 nF 50 V`, `D3` `1N5819-E3/54`) feeding `J4` (`Pin 1 = +12V_SCREEN`, `Pin 2 = GND`) from `+12V_RAW`; verify schematic connectivity and run KiCad ERC (or structural netlist validation if `kicad-cli` is unavailable) with zero errors.
- [x] 3.3 Update `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` to place `J4`, `Q1`, `Q2`, `R4`–`R7`, `C12`, and `D3` in the power zone with `+12V` / `GND` silkscreen labels at `J4`, route `+12V_RAW -> Q1 -> +12V_SCREEN -> J4` with `>= 1.5 mm` copper pours/traces isolated from `POT_WIPER`/`ENC_A`/`ENC_B`/`CADENCE`, and preserve solid `B.Cu` ground continuity (expanding the board outline slightly if needed for clearance); verify DRC clearance and zero unrouted nets.
- [x] 3.4 Update `hardware/BOM.csv`, `docs/hardware_design.md`, and `README.md` with the exact DigiKey-sourced MPNs, packages, ratings, RefDes (`J4`, `Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`), circuit schematic/soft-start explanation, polarity check warning, and `10 min` screen standby timeout summary; verify every added RefDes in the schematic matches `hardware/BOM.csv` and `docs/hardware_design.md` 1:1.

## 4. End-to-End Integration Verification

- [x] 4.1 Run the full native test suite (`pio test -e native`) and full ESP32-C6 firmware build (`pio run -e esp32-c6-devkitc-1`) and verify all tests pass with zero warnings or regressions across `FrameLed`, BLE, motor, and `ScreenPower`.
- [x] 4.2 Review `git diff` across KiCad files, BOM, firmware, and docs against `specs/screen-power-control/spec.md` and `specs/controller-pcb/spec.md` to confirm every requirement and scenario is satisfied.

## Workflow follow-up

- Bench-verify switched `12 V` polarity, soft-start ramp, and standby cut-off on assembled hardware before permanently connecting the bike's display.
- Archive the OpenSpec change after implementation and review are complete.
