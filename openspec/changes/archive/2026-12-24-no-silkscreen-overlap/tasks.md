# Tasks

## 1. Fix Front Silkscreen Overlaps on Controller PCB

- [x] 1.1 Reposition `J3` `Reference` text (`F.SilkS`) clear of `1:VIN 2:GND 3:5V 4:MCU` and reposition `C6` `Reference` text (`F.SilkS`) clear of `BZ1`'s silkscreen circle and `C6`'s `+` mark in `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`, verifying zero `silk_overlap` warnings for `J3`/`C6` in `kicad-cli pcb drc`.
- [x] 1.2 Reposition `JP2` `Reference` text (`F.SilkS`) clear of `C5`'s silkscreen circle and separate `12V BYPASS` from `12V SCR +/-` above `J4` in `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`, verifying zero `silk_overlap` warnings for `JP2`/`C5`/`J4` in `kicad-cli pcb drc`.

## 2. End-to-End Validation

- [x] 2.1 Run `kicad-cli pcb drc --refill-zones --save-board --schematic-parity` on `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` (confirming `0` DRC errors, `0` unconnected items, and `0` `silk_overlap` warnings), run `pwsh -File hardware/verify_trace_widths.ps1` (or `powershell -ExecutionPolicy Bypass -File hardware/verify_trace_widths.ps1`), and inspect `kicad-cli pcb render --side top` to confirm all silkscreen labels are legible and unobstructed.
