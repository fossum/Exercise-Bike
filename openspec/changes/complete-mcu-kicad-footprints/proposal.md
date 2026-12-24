# Proposal

## Why

The two MCU board footprints in `hardware/echelon_ex5s_controller/Project_Footprints.pretty/` (`Seeed_XIAO_ESP32S3.kicad_mod` and `ESP32-C6-DevKitC-1.kicad_mod`) were authored only for the nets used by the Exercise-Bike carrier board and cannot be reused across other KiCad projects. `ESP32-C6-DevKitC-1.kicad_mod` uses ad-hoc `MP*` and duplicated `"3"` pad numbers instead of standard sequential pin numbering across all 32 header pins, and `Seeed_XIAO_ESP32S3.kicad_mod` omits the Seeed Studio XIAO ESP32S3's underside SMD pads (`BAT+`, `BAT-`, and bottom debug/control test pads).

## What Changes

- **Complete `Seeed_XIAO_ESP32S3.kicad_mod` (`hardware/echelon_ex5s_controller/Project_Footprints.pretty/Seeed_XIAO_ESP32S3.kicad_mod`)**:
  - Preserve the 14 standard `2.54 mm` edge through-hole pads (`1`–`14`) and `17.8 mm × 21.0 mm` outline.
  - Add the underside SMD landing pads on `F.Cu` / `F.Mask` (with matching silkscreen/fab documentation and pin numbering) corresponding to the XIAO ESP32S3's bottom pads (`BAT+`, `BAT-`, and the bottom JTAG/control/USB test pads) per Seeed Studio's mechanical drawing.
  - Ensure edge pads and bottom pads have unique, unambiguous pad numbers and clean keepout/courtyard geometry so the footprint can be used both with pin headers and direct surface/hybrid mounting.
- **Complete `ESP32-C6-DevKitC-1.kicad_mod` (`hardware/echelon_ex5s_controller/Project_Footprints.pretty/ESP32-C6-DevKitC-1.kicad_mod`)**:
  - Replace all ad-hoc `MP1`–`MP19` and duplicate `"3"` pad numbers with a complete, sequential, non-duplicate numbering scheme (`1`–`32`) covering every pin on both `1×16` headers (`J1` and `J3`, `22.86 mm` row spacing, `2.54 mm` pitch).
  - Update the board outline, silkscreen, `F.Fab` USB/antenna orientation indicators, and courtyard to match Espressif's `25.4 mm × 51.8 mm` `ESP32-C6-DevKitC-1` mechanical envelope.
- **Keep Controller Schematic & PCB Synchronized (`hardware/echelon_ex5s_controller/`)**:
  - Update the `Custom:Seeed_XIAO_ESP32S3` symbol in `echelon_ex5s_controller.kicad_sch` with pins for the new bottom pads (marked no-connect on the carrier schematic where unused).
  - Sync the updated `Seeed_XIAO_ESP32S3` footprint into `echelon_ex5s_controller.kicad_pcb`, verify no trace/via/pad clearance conflicts under `U1`, and pass `kicad-cli pcb drc` and `hardware/verify_trace_widths.ps1`.

## Capabilities

### New Capabilities

### Modified Capabilities
- `controller-pcb`: Require complete, reusable, non-duplicate pad definitions for `Seeed_XIAO_ESP32S3` (including underside SMD pads) and `ESP32-C6-DevKitC-1` (all 32 header pins sequentially numbered) in `Project_Footprints.pretty/`, with `echelon_ex5s_controller.kicad_sch` and `echelon_ex5s_controller.kicad_pcb` kept synchronized and DRC-clean.

## Impact

- **KiCad Footprints**: `hardware/echelon_ex5s_controller/Project_Footprints.pretty/Seeed_XIAO_ESP32S3.kicad_mod`, `hardware/echelon_ex5s_controller/Project_Footprints.pretty/ESP32-C6-DevKitC-1.kicad_mod`.
- **Controller Schematic & PCB**: `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch`, `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`.
- **Firmware**: No firmware changes; `include/pins.h` GPIO assignments remain unchanged.
