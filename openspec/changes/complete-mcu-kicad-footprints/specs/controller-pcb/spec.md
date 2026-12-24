# Spec Delta

## ADDED Requirements

### Requirement: Complete reusable Seeed_XIAO_ESP32S3 footprint with bottom pads
The `Seeed_XIAO_ESP32S3` footprint in `hardware/echelon_ex5s_controller/Project_Footprints.pretty/Seeed_XIAO_ESP32S3.kicad_mod` SHALL define all 14 `2.54 mm` edge through-hole pads (`1`–`14`) plus the underside SMD landing pads (`BAT+`, `BAT-`, and bottom control/debug/USB test pads) on `F.Cu` and `F.Mask` with unique pad numbers, accurate `17.8 mm × 21.0 mm` outline, and `F.Fab`/`F.SilkS` orientation markings.

#### Scenario: Inspecting Seeed_XIAO_ESP32S3 pad completeness and uniqueness
- **WHEN** `hardware/echelon_ex5s_controller/Project_Footprints.pretty/Seeed_XIAO_ESP32S3.kicad_mod` is inspected
- **THEN** it contains the 14 edge through-hole pads (`1`–`14`) and all underside SMD pads on `F.Cu`/`F.Mask` with zero duplicate pad numbers and documented `BAT+`/`BAT-` and test-pad coordinates matching Seeed Studio's mechanical drawing

#### Scenario: Synchronizing carrier schematic and PCB with updated XIAO footprint
- **WHEN** `Seeed_XIAO_ESP32S3` in `echelon_ex5s_controller.kicad_sch` and `echelon_ex5s_controller.kicad_pcb` is updated from `Project_Footprints.pretty`
- **THEN** every footprint pad maps to a corresponding symbol pin (unused bottom pads marked no-connect), no carrier traces or vias violate pad clearances under `U1`, and `kicad-cli pcb drc` reports zero errors

### Requirement: Complete reusable ESP32-C6-DevKitC-1 footprint with sequential numbering
The `ESP32-C6-DevKitC-1` footprint in `hardware/echelon_ex5s_controller/Project_Footprints.pretty/ESP32-C6-DevKitC-1.kicad_mod` SHALL define all 32 header pads across both `1×16` `2.54 mm` rows (`22.86 mm` row spacing) using unique, sequential pad numbers (`1`–`32`), removing all ad-hoc `MP*` and duplicate `"3"` pad numbers, with `25.4 mm × 51.8 mm` outline and USB/antenna orientation markings.

#### Scenario: Inspecting ESP32-C6-DevKitC-1 pad numbering and mechanical envelope
- **WHEN** `hardware/echelon_ex5s_controller/Project_Footprints.pretty/ESP32-C6-DevKitC-1.kicad_mod` is inspected
- **THEN** all 32 through-hole pads are numbered uniquely `1`–`32` in standard counter-clockwise DIP order (`1`–`16` down `J1`, `17`–`32` up `J3`), with `22.86 mm` row pitch, `2.54 mm` pin pitch, and `25.4 mm × 51.8 mm` board outline
