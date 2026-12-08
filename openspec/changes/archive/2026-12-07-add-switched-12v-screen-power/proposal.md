# Proposal

## Why

The exercise bike's built-in display runs off the bike's `12 V` rail, which is currently terminated on the main controller carrier PCB (`J1` Pin 8 `+12V_RAW` / Pin 9 `GND`) with no passthrough output or firmware power control. Adding a switchable 2-pin `12 V` passthrough connector (`J4`) driven by a high-side soft-start MOSFET switch lets the controller power the screen cleanly off the existing `12 V` supply and automatically cut screen power after an extended standby timeout—saving energy and eliminating screen glow when the bike is idle, without rebooting the screen during brief mid-ride pauses.

## What Changes

- **Main Controller Carrier Hardware (`hardware/echelon_ex5s_controller/`)**:
  - Add a 2-pin `2.54 mm` (`0.1"`) pitch vertical JST-compatible output connector (`J4`: `Pin 1 = +12V_SCREEN`, `Pin 2 = GND`) passing through the `12 V` rail (up to `3 A` continuous) to power the bike's display.
  - Add a silent high-side P-channel MOSFET load switch (`Q1`: `SI4435DDY-T1-GE3`, SO-8, `-30 V`, `V_GS(max) = ±20 V`, `R_DS(on) ≤ 24 mΩ`) driven by a logic-level low-side N-channel MOSFET (`Q2`: `BSS138-7-F`, SOT-23) with a gate voltage divider (`R4 = 100 kΩ`, `R5 = 22 kΩ`), controlled soft-start capacitor (`C12 = 100 nF` across `Q1` S–G to limit capacitive display inrush), MCU input series resistor and boot-off pull-down (`R6 = 1 kΩ`, `R7 = 100 kΩ`), and inductive turn-off catch Schottky diode (`D3`: `1N5819-E3/54`).
  - Route `ESP32-C6-DevKitC-1` `GPIO 18` (`SCREEN_PWR_PIN`, header `J3` Pin 10 — non-strapping, adjacent to the right-hand power area) to the switch driver so the screen output stays safely OFF during MCU reset/boot and is driven HIGH by firmware when awake.
  - Enforce `>= 1.5 mm` copper pours/traces on `1 oz` copper for the `+12V_RAW → Q1 → +12V_SCREEN → J4` path, routed away from analog/sensor signals (`POT_WIPER`, `ENC_A/B`, `CADENCE`).
- **Firmware Screen Power Control (`include/`, `src/`, `test/`)**:
  - Assign `constexpr int SCREEN_PWR_PIN = 18;` in `include/pins.h` (set `-1` when unwired).
  - Add a platform-independent, host-testable `ScreenPower` controller (`include/screen_power.h`, `src/screen_power.cpp`) with a separate configurable standby inactivity timeout (default `600000 ms` / 10 minutes, independent of `FrameLed`'s `60 s` timeout) so brief pauses do not reboot the screen.
  - Wire `ScreenPower` into `src/main.cpp` sharing the same activity and wake triggers as `FrameLed` (crank cadence `rpm > 0`, rotary encoder movement, BLE connect/disconnect, BLE target resistance commands, active Echelon workout streaming, Echelon `0x71` LED commands, serial manual overrides, and active Wi-Fi OTA), powering the screen ON on boot and on wake, and cutting `12 V` output once the screen standby timeout expires.
  - Add native Unity unit tests under `test/test_screen_power/`.
- **Documentation & BOM**:
  - Update `hardware/BOM.csv`, `docs/hardware_design.md`, `docs/pinouts.md`, and `README.md` with `J4`, the high-side switch schematic/BOM entries, `GPIO 18` (`SCREEN_PWR_PIN`), soft-start/boot-off electrical notes, and standby timeout behavior.
- **Out of Scope**:
  - Changes to the standalone 4-pin 5V buck breakout (`hardware/ap63300_breakout/`).
  - Persisting screen standby timeout settings in NVS or exposing a new BLE GATT characteristic to toggle screen power.
  - Adding the 2-pin Frame LED connector (`GPIO 10`) to the carrier PCB (tracked separately).
  - Physical PCB fabrication and bench bring-up testing.

## Capabilities

### New Capabilities
- `screen-power-control`: Firmware control of the switched `12 V` screen power rail (`ScreenPower`), covering GPIO initialization, polarity and unwired (`-1`) handling, redundant write suppression, independent extended standby inactivity timeout, shared activity/wake triggers, wraparound-safe timing, and injectable hardware writers for native testing.

### Modified Capabilities
- `controller-pcb`: Add the 2-pin `2.54 mm` JST-compatible switched `12 V` screen output connector (`J4`), the high-side P-MOSFET + N-MOSFET soft-start switching stage (`Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`) with fail-safe boot-off and inductive turn-off clamping, `>= 1.5 mm` power routing isolated from analog/sensor traces, `GPIO 18` (`SCREEN_PWR`) assignment on `ESP32-C6-DevKitC-1`, and corresponding BOM/documentation updates.

## Impact

- **Hardware / KiCad**:
  - `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch` and `.kicad_pcb`
  - `hardware/echelon_ex5s_controller/Project_Footprints.pretty/` (updated `ESP32-C6-DevKitC-1.kicad_mod` pad for `GPIO 18`, plus footprints for `J4` 1×2 2.54 mm JST-compatible header, `SO-8`, `SOT-23-3`, `0805`, `DO-41` as needed)
  - `hardware/BOM.csv`
- **Firmware & Tests**:
  - `include/pins.h`, `include/screen_power.h`, `src/screen_power.cpp`, `src/main.cpp`
  - `test/test_screen_power/test_screen_power.cpp`
- **Documentation**:
  - `docs/pinouts.md`, `docs/hardware_design.md`, `README.md`
- **Specs**:
  - New spec: `openspec/changes/add-switched-12v-screen-power/specs/screen-power-control/spec.md`
  - Delta spec: `openspec/changes/add-switched-12v-screen-power/specs/controller-pcb/spec.md`
