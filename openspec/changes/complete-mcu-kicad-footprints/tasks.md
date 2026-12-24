# Tasks

## 1. Complete `Seeed_XIAO_ESP32S3` Footprint

- [x] 1.1 Look up Seeed Studio's official XIAO ESP32S3 mechanical drawing / OPL KiCad footprint to confirm the exact underside pad coordinates, pad sizes (`BAT+`/`BAT-` and circular test/JTAG/reset/USB pads), and pin names; verify all coordinates against the `17.8 mm × 21.0 mm` outline.
- [x] 1.2 Update `hardware/echelon_ex5s_controller/Project_Footprints.pretty/Seeed_XIAO_ESP32S3.kicad_mod` to add all underside SMD pads on `F.Cu` and `F.Mask` with unique, non-duplicate pad numbers and clear `F.Fab` markings while preserving the 14 edge through-hole pads (`1`–`14`), and verify the footprint opens cleanly in KiCad / `kicad-cli fp export svg`.

## 2. Complete `ESP32-C6-DevKitC-1` Footprint

- [x] 2.1 Update `hardware/echelon_ex5s_controller/Project_Footprints.pretty/ESP32-C6-DevKitC-1.kicad_mod` to renumber all 32 pads sequentially (`1`–`32` counter-clockwise: `1`–`16` down `J1`, `17`–`32` up `J3`), removing all `MP*` and duplicate `"3"` pads, and set the board outline, courtyard, and USB/antenna `F.Fab`/`F.SilkS` markings to Espressif's `25.4 mm × 51.8 mm` envelope; verify the footprint exports cleanly with `kicad-cli fp export svg` and has 32 unique pad numbers.

## 3. Synchronize Controller Schematic, PCB, and Validate

- [x] 3.1 Update the `Custom:Seeed_XIAO_ESP32S3` symbol in `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch` to include pins for the newly added underside pads (marking unused pads with no-connect flags) and verify `kicad-cli sch erc` reports zero new errors.
- [x] 3.2 Update the embedded `Seeed_XIAO_ESP32S3` footprint for `U1` in `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`, reroute any `F.Cu` traces/vias under `U1` that collide with the new underside pads, and verify zero DRC errors and end-to-end trace width compliance by running `kicad-cli pcb drc` and `powershell -ExecutionPolicy Bypass -File hardware/verify_trace_widths.ps1`.
