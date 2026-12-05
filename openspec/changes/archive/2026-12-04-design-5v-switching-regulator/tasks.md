# Tasks

> **Scope Note**: The initial main controller PCB has not yet been created; these tasks capture the planned KiCad schematic, PCB layout, and documentation deliverables for when hardware implementation begins. Physical fabrication and bench verification are deferred.

## 1. Standalone AP63300 Breakout Project (`hardware/ap63300_breakout/`)

- [x] 1.1 Create the standalone KiCad 7/8 sub-project (`hardware/ap63300_breakout/ap63300_5v_breakout.kicad_pro`, `.kicad_sch`, `.kicad_pcb`) containing `U3` (`AP63300QWU-7`), `L1` (`6.8µH`), `C1` (`10µF` 50V), `C2A`/`C2B` (`2 × 22µF` 16V), `C3` (`100nF` 50V), `C4` (`47pF` 50V), `R1` (`158kΩ` 1%), and `R2` (`30.1kΩ` 1%) routed to a `1×4` `2.54mm` (`0.1"`) header (`VIN`, `GND`, `EN`, `VOUT`), and verify schematic ERC passes with zero errors
- [x] 1.2 Lay out `ap63300_5v_breakout.kicad_pcb` enforcing `C1` `< 2mm` from `U3` Pins 3/4, uninterrupted `B.Cu` ground plane with stitching vias at `U3` Pin 4 and `C1`/`C2A`/`C2B` ground pads, compact `SW` copper, and `≥ 1.5mm` copper pours on `VIN`, `SW`, and `VOUT`, and verify PCB DRC passes with zero errors

## 2. Main Controller Schematic Integration (`echelon_ex5s_controller.kicad_sch`)

- [x] 2.1 Integrate the discrete `AP63300QWU-7` 5V buck sub-circuit (or optional 4-pin breakout socket footprint) into the initial `echelon_ex5s_controller.kicad_sch` with `D1` (`1N5822RLG`) in series with the `+12V` input rail (`+12V_RAW` → `+12V_PROT`, aligned to 9-pin bike connector Pin 8 per `docs/pinouts.md` or dedicated `J1` Pin 1), and verify net connectivity in schematic ERC
- [x] 2.2 Split `+5V_BUCK_MAIN` into `+5V_MOTOR` (feeding `U2: TB6612FNG` `VM` with `C5 = 470µF/25V` and `C7 = 100nF/50V`) and diode-isolated `+5V_LOGIC` via `D2` (`1N5819-E3/54`) feeding `U1: ESP32-C6-DevKitC-1` `5V` (with `C6 = 470µF/25V` and `C8 = 100nF/50V`), retain `C9` (`100nF`) on `POT_WIPER` (`GPIO 2`), and wire `GPIO 7` (`PIN_STBY`) directly to `U2` `STBY`, verifying schematic ERC passes with zero errors

## 3. Main Controller PCB Layout (`echelon_ex5s_controller.kicad_pcb`)

- [x] 3.1 Enforce power-stage layout rules on `echelon_ex5s_controller.kicad_pcb`: `C1` `< 2mm` from `U3` Pins 3/4, uninterrupted `B.Cu` solid ground pour with stitching vias adjacent to `U3` Pin 4 and `C1`/`C2A`/`C2B` grounds, `≥ 1.5mm` copper polygons on `VIN`, `SW`, `+5V_BUCK_MAIN`, and `+5V_MOTOR` (1 oz copper), and routing `POT_WIPER` (`GPIO 2`), `ENC_A`/`B`, and `CADENCE` away from `L1` and `SW`, verifying PCB DRC passes with zero errors

## 4. Hardware BOM & Documentation

- [x] 4.1 Create/update the hardware `BOM.csv` and `README.md` (plus `docs/pinouts.md` power notes) with the exact DigiKey MPNs for `U3`, `L1`, `C1`–`C9`, `R1`, `R2`, `D1`, and `D2` and document the split-rail architecture (`+5V_MOTOR` vs. diode-isolated `+5V_LOGIC` at ~4.6V on the `ESP32-C6` `5V` pin), verifying every RefDes matches the schematics
