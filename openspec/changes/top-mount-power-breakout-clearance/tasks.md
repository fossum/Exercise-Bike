# Tasks

## 1. Carrier PCB Layout & Breakout Clearance

- [x] 1.1 Add a `38.0 mm × 32.0 mm` top-mount `ap63300_5v_breakout` keepout/courtyard outline (`F.Fab` / `User.Comments`) anchored to `J3` on `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` and verify `J3`/`U1` spacing leaves the full `32.0 mm` height clear of `U1`'s headers (`kicad-cli pcb render` top view).
- [x] 1.2 Relocate `C5` (`470 µF` 25V, `+5V_MOTOR`), `C6` (`470 µF` 25V, `+5V_LOGIC`), and `BZ1` (`PS1240P02BT`) outside the `J3` top-mount breakout shadow while keeping `C7`/`C8` (`100 nF` HF decoupling) adjacent to `U2`/`U1`, and re-route `+5V_MOTOR`, `+5V_LOGIC`, and `BUZZER` traces (`≥ 1.5 mm` on power rails) without encroaching on `H1`–`H4` keepouts or analog/sensor traces (`POT_WIPER`, `ENC_A`/`ENC_B`, `CADENCE`).

## 2. Documentation & Validation

- [x] 2.1 Update `docs/hardware_design.md` (and `hardware/BOM.csv` if any capacitor package/height changes) to document top-side `J3` mounting of `ap63300_5v_breakout` and flat bottom-side case clearance; verify documentation matches final PCB RefDes/positions.
- [x] 2.2 Re-fill PCB zones and run end-to-end validation: `kicad-cli pcb drc --schematic-parity` (zero unconnected items, zero clearance/courtyard violations), `powershell -ExecutionPolicy Bypass -File hardware/verify_trace_widths.ps1`, and `kicad-cli pcb render --side top` visual inspection confirming zero tall-component interference over `J3`.
