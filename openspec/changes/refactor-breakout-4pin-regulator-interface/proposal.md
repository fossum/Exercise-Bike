# Proposal

## Why

The standalone `AP63300QWU-7` breakout board (`hardware/ap63300_breakout/`) currently exposes a `1×4` header ordered `VIN, GND, EN, VOUT` and omits both input reverse-polarity protection (`D1`) and the diode-isolated microcontroller rail (`D2` / `+5V_LOGIC`). Because Pin 3 is `EN` instead of `VOUT`, it is not pin-compatible with standard 3-pin 12V-to-5V regulators (e.g., 7805 / R-78 / Pololu drop-in bucks ordered `VIN, GND, VOUT`), and the main controller (`hardware/echelon_ex5s_controller/`) currently embeds the discrete buck stage directly rather than accepting a pluggable regulator module.

Redesigning the standalone breakout as a self-contained KiCad project with a `1×4` header matching the standard 3-pin 12V-to-5V regulator footprint on Pins 1–3 (`VIN`, `GND`, `VOUT`) plus a 4th pin (`VOUT_MCU`) for diode-isolated, decoupled microcontroller power—and updating the main controller to accept this 4-pin module with a Pin 3↔Pin 4 bridge option—lets builders either plug in the custom isolated AP63300 breakout or drop in any off-the-shelf 3-pin 12V-to-5V regulator and bridge Pin 3 to Pin 4.

## What Changes

- **Standalone 5V Buck Breakout (`hardware/ap63300_breakout/`)**:
  - Reassign the `1×4` `2.54mm` (`0.1"`) pin header (`J1`) to match standard 3-pin 12V-to-5V regulators on Pins 1–3 plus isolated microcontroller power on Pin 4:
    - Pin 1: `VIN` (`+12V_RAW`, 3.8V–32V input)
    - Pin 2: `GND`
    - Pin 3: `VOUT` (`+5V_BUCK_MAIN`, unisolated primary 5V rail, up to 3A)
    - Pin 4: `VOUT_MCU` (`+5V_LOGIC`, `~4.6V` diode-isolated microcontroller 5V rail)
  - Move reverse-polarity Schottky protection (`D1`: `1N5822RLG`) onto the breakout's `VIN` input (`VIN` → `+12V_PROT`) so the standalone board is self-protected.
  - Move logic-rail isolation Schottky (`D2`: `1N5819-E3/54`) plus compact local output decoupling (`C_MCU_BULK`, `C_MCU_HF`) onto the breakout between `+5V_BUCK_MAIN` and Pin 4 (`VOUT_MCU`).
  - Configure `U3` Pin 2 (`EN`) for automatic startup (`R3`: `100kΩ` pull-up to `+12V_PROT`) and expose `EN` on a dedicated off-header test pad (`TP_EN`) instead of header Pin 3.
- **Main Controller Carrier PCB (`hardware/echelon_ex5s_controller/`)**:
  - Replace the embedded discrete `AP63300QWU-7` buck stage (`U3`, `L1`, `C1`–`C4`, `R1`–`R3`, `D1`, `D2`) with a `1×4` `2.54mm` regulator module socket (`U3` / `J3`) matching the breakout pinout (`Pin 1 = +12V_RAW`, `Pin 2 = GND`, `Pin 3 = +5V_MOTOR`, `Pin 4 = +5V_LOGIC`).
  - Add an open-by-default solder jumper / 2-pin bridge (`JP1`) between Pin 3 (`+5V_MOTOR`) and Pin 4 (`+5V_LOGIC`) so builders using a standard 3-pin 12V-to-5V regulator (Pins 1–3 only) can bridge Pin 3 to Pin 4 to power the MCU.
  - Retain carrier-side local bulk/HF decoupling (`C5`/`C7` at `TB6612FNG` `VM`, `C6`/`C8` at `ESP32-C6` `5V`), potentiometer ADC filtering (`C9` on `POT_WIPER`), and `GPIO 7` (`PIN_STBY`) wiring to `TB6612FNG` `STBY`.
- **Documentation & BOM**:
  - Update `hardware/BOM.csv`, `docs/hardware_design.md`, and `README.md` to reflect the revised 4-pin breakout architecture, component board assignments, and 3-pin regulator bridge option.
- **Out of Scope**:
  - Firmware code changes (`include/pins.h` and all firmware specs remain unchanged).
  - Physical PCB fabrication and bench bring-up testing.

## Capabilities

### New Capabilities
<!-- None: extends and updates the existing `power-regulation` capability. -->

### Modified Capabilities
- `power-regulation`: Update standalone breakout pinout (`VIN, GND, VOUT, VOUT_MCU`), move `D1` reverse-polarity protection and `D2` + local MCU decoupling onto the breakout with auto-start `EN` (`TP_EN`), add carrier-board 4-pin regulator socket with Pin 3↔Pin 4 bridge fallback for standard 3-pin regulators, and update BOM/documentation requirements.

## Impact

- **Hardware / KiCad**:
  - `hardware/ap63300_breakout/ap63300_5v_breakout.kicad_sch` and `.kicad_pcb` (revised 4-pin header pinout, added `D1`, `D2`, `R3`, `TP_EN`, and local `VOUT_MCU` decoupling, updated PCB layout/routing and ERC/DRC).
  - `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch` and `.kicad_pcb` (replaced embedded discrete buck stage with 4-pin regulator module socket + `JP1` Pin 3↔Pin 4 solder bridge, updated PCB layout/routing and ERC/DRC).
- **Documentation & BOM**:
  - `hardware/BOM.csv`, `docs/hardware_design.md`, `README.md`.
- **Specs**:
  - Delta spec under `openspec/changes/refactor-breakout-4pin-regulator-interface/specs/power-regulation/spec.md`.
- **Firmware**:
  - None.
