# Proposal

## Why

The controller carrier PCB (`hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`) currently has four `silk_overlap` DRC warnings where reference designators and connector labels collide (`J3` vs `1:VIN 2:GND 3:5V 4:MCU`, `12V BYPASS` vs `12V SCR +/-`, `C6` vs `BZ1`, and `JP2` vs `C5`). Overlapping silkscreen text makes assembly, jumper configuration, and harness verification error-prone.

## What Changes

- Add a spec-level requirement under `controller-pcb` that all front-silkscreen (`F.SilkS`) reference designators, pin/jumper labels, and component outlines SHALL NOT overlap each other (`0` `silk_overlap` DRC violations).
- Reposition the four overlapping `F.SilkS` items on `echelon_ex5s_controller.kicad_pcb` (`J3` RefDes vs `1:VIN 2:GND 3:5V 4:MCU`, `12V BYPASS` vs `12V SCR +/-`, `C6` RefDes vs `BZ1` outline, and `JP2` RefDes vs `C5` outline) so every label is legible and meets the `0.10 mm` silkscreen clearance rule.
- Verify `0` `silk_overlap` warnings via `kicad-cli pcb drc` and visual inspection of `kicad-cli pcb render --side top`.

## Capabilities

### New Capabilities

### Modified Capabilities
- `controller-pcb`: Require zero `F.SilkS` silkscreen-to-silkscreen overlaps (`0` `silk_overlap` DRC violations) across all reference designators, connector/jumper labels, and component outlines.

## Impact

- `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` (silkscreen text positions only; no copper or footprint pad changes)
- `openspec/specs/controller-pcb/spec.md`
