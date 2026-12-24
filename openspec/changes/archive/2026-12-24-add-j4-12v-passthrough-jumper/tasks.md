# Tasks

## 1. Schematic & PCB Implementation

- [x] 1.1 Add `JP2` (`Jumper:SolderJumper_2_Open`, footprint `Project_Footprints:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm`) to `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch` bridging `/+12V_RAW` (Pad 1) to `/+12V_SCREEN` (Pad 2), with a comment matching `JP1`'s style noting it is open by default.
- [x] 1.2 Place `JP2` on `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` adjacent to `Q1`/`J4` without overlapping courtyards or labels, add a clear `F.SilkS` label (`>= 0.8 mm` height), and route `>= 1.5 mm` copper from `/+12V_RAW` to `JP2.1` and from `JP2.2` to `/+12V_SCREEN` (`J4.1`).

## 2. Documentation & Verification Script

- [x] 2.1 Update `hardware/verify_trace_widths.ps1` to verify the new high-current bypass paths (`J1.8 -> JP2.1` on `/+12V_RAW` and `JP2.2 -> J4.1` on `/+12V_SCREEN`) at `>= 1.5 mm`.
- [x] 2.2 Document `JP2` (default open, solder-bridge for always-on `12 V` passthrough to `J4`, bypasses `Q1`/`D7` standby control, solid solder fillet recommended for `3 A` loads) in `hardware/BOM.csv`, `docs/hardware_design.md`, and `docs/pinouts.md`.

## 3. End-to-End Validation

- [x] 3.1 Run `pwsh -NoProfile -ExecutionPolicy Bypass -File hardware/verify_trace_widths.ps1` and confirm all paths (including `J1.8 -> JP2.1` and `JP2.2 -> J4.1`) pass with `0` overlapping segments.
- [x] 3.2 Run `kicad-cli pcb drc hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` and confirm `0` unconnected items, `0` new clearance errors, and `0` `silk_overlap` warnings.

## Workflow follow-up

- Archive the change with `openspec archive add-j4-12v-passthrough-jumper` after implementation and review are complete.
- Verify the archived result and synced main spec (`openspec/specs/controller-pcb/spec.md`).
