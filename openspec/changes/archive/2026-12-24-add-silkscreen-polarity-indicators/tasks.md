# Tasks

## 1. Local Footprint Library Updates (`Project_Footprints.pretty/`)

- [x] 1.1 Update `CP_Radial_D8.0mm_P3.50mm.kicad_mod` to add an external `+` polarity mark (`fp_line` cross on `F.SilkS`) on the positive (`Pad 1`) side outside the `r = 4.0 mm` circle, verifying clean KiCad syntax.
- [x] 1.2 Confirm `D_DO-41_SOD81_P10.16mm_Horizontal.kicad_mod` carries the `0.25 mm` cathode bar at `x = -1.8` (`Pad 1` side) and clearance-safe lead lines.
- [x] 1.3 Update `Seeed_XIAO_ESP32S3.kicad_mod` (Pin 1 dot + USB-C end mark), `Adafruit_TB6612.kicad_mod` (Pin 1 dot), `SOIC-8_3.9x4.9mm_P1.27mm.kicad_mod` (Pin 1 dot), and `SOT-23.kicad_mod` (Pin 1 dot) on `F.SilkS`, verifying zero pad overlap.
- [x] 1.4 Update `PinHeader_1x02_P2.54mm_Vertical.kicad_mod`, `PinHeader_1x03_P2.54mm_Vertical.kicad_mod`, `PinHeader_1x04_P2.54mm_Vertical.kicad_mod`, and `PinHeader_1x09_P2.54mm_Vertical.kicad_mod` to add an external Pin 1 marker adjacent to `Pad 1` on `F.SilkS`, verifying clean syntax.

## 2. Main Controller Carrier PCB (`echelon_ex5s_controller.kicad_pcb`)

- [x] 2.1 Update embedded footprints `C5` (`/+5V_MOTOR`) and `C6` (`/+5V_LOGIC`) to add the external `F.SilkS` `+` polarity indicator on the `Pad 1` side outside the `8.0 mm` body circle, verifying no collision with `J3`, `C7`, pads, or reference text.
- [x] 2.2 Update embedded footprint `D3` (`1N5819`, rotated `180°`) to match the library's `0.25 mm` cathode bar (`Pad 1`, `/+12V_SCREEN`) and clearance-safe lead lines on `F.SilkS`.
- [x] 2.3 Update embedded footprints `U1` (`Seeed_XIAO_ESP32S3`), `U2` (`Adafruit_TB6612`), `Q1` (`SI4435DDY`), and `Q2` (`BSS138`) to include `F.SilkS` Pin 1 markers (plus USB-C end mark on `U1`), verifying orientation against pad nets.
- [x] 2.4 Update embedded footprints `J1`–`J5` to include external `F.SilkS` Pin 1 markers adjacent to `Pad 1`, verifying no collision with board-level legends (`LED -/+`, `ENC`, `BIKE 9P`, `12V SCR +/-`, `4:MCU 3:5V 2:GND 1:VIN`).

## 3. AP63300 Breakout PCB (`ap63300_5v_breakout.kicad_pcb`)

- [x] 3.1 Add `F.SilkS` body rectangle, prominent cathode band/bar (`>= 0.25 mm`), and clearance-safe lead lines to `D1` (`1N5822RLG`, `DO-201AD`) aligned to `Pad 1` (`/+12V_PROT`).
- [x] 3.2 Add `F.SilkS` body rectangle, prominent cathode band/bar (`>= 0.25 mm`), and clearance-safe lead lines to `D2` (`1N5819-E3/54`, `DO-41`, rotated `90°`) aligned to `Pad 1` (`/VOUT_MCU`).
- [x] 3.3 Add `F.SilkS` body outline and Pin 1 marker to `U3` (`AP63300QWU-7`, `TSOT-23-6`, `Pad 1` = `/FB`) and a Pin 1 marker to `J1` (`Breakout_1x4`, `Pad 1` = `/VIN`), verifying clearance from pads and the `VIN GND 5V MCU` legend.

## 4. Verification & Validation

- [x] 4.1 Run end-to-end PCB validation on both boards: execute `powershell -ExecutionPolicy Bypass -File hardware/verify_trace_widths.ps1` (verifying no trace-width regressions) and run `kicad-cli pcb drc` on both `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` and `hardware/ap63300_breakout/ap63300_5v_breakout.kicad_pcb`, confirming zero new silkscreen-on-pad or clearance DRC errors.
- [x] 4.2 Visually inspect the rendered `F.SilkS` layer for both PCBs to confirm `C5`, `C6`, `D1`–`D3`, `U1`–`U3`, `Q1`–`Q2`, controller `J1`–`J5`, and breakout `J1` indicators are unmistakable and legible outside component bodies.

## Workflow follow-up

- Archive the change with `openspec archive add-silkscreen-polarity-indicators` after implementation and review are complete.
- Verify the archived result and synced main specs (`controller-pcb` and `power-regulation`).
