# Design

## Context

See `proposal.md` for motivation. Currently in `hardware/echelon_ex5s_controller/Project_Footprints.pretty/`:
- `Seeed_XIAO_ESP32S3.kicad_mod` defines only the 14 edge through-hole pads (`1`–`14`) on a `17.8 mm × 21.0 mm` outline (`±7.62 mm` X, `-7.62..+7.62 mm` Y) and omits the underside SMD pads on the Seeed Studio XIAO ESP32S3.
- `ESP32-C6-DevKitC-1.kicad_mod` defines 32 through-hole pads (`±11.43 mm` X, `-19.05..+19.05 mm` Y) with ad-hoc `MP1`–`MP19` and four duplicate `"3"` pad numbers tailored to an earlier schematic, and uses a `27.0 mm × 44.0 mm` silkscreen box rather than Espressif's `25.4 mm × 51.8 mm` board dimensions.
- `echelon_ex5s_controller.kicad_pcb` embeds `Project_Footprints:Seeed_XIAO_ESP32S3` for `U1`, and `echelon_ex5s_controller.kicad_sch` embeds `Custom:Seeed_XIAO_ESP32S3`.

## Goals / Non-Goals

**Goals:**
- Make both `Seeed_XIAO_ESP32S3.kicad_mod` and `ESP32-C6-DevKitC-1.kicad_mod` complete, self-contained, and reusable in any KiCad project without project-specific pin hacks.
- Accurately model the XIAO ESP32S3 underside SMD pads on `F.Cu`/`F.Mask` (the carrier's top copper layer, which mates with the module's bottom pads) using Seeed Studio's official mechanical drawing / OPL KiCad Library coordinates.
- Keep `echelon_ex5s_controller.kicad_sch` and `echelon_ex5s_controller.kicad_pcb` synchronized with `Seeed_XIAO_ESP32S3.kicad_mod` and DRC-clean.

**Non-Goals:**
- Changing firmware (`include/pins.h`) or any electrical net assignments on the Exercise-Bike controller PCB.
- Replacing `U1` on the Exercise-Bike controller PCB with `ESP32-C6-DevKitC-1` (the carrier remains designed for `Seeed_XIAO_ESP32S3`).
- Adding XIAO ESP32S3 Sense's 30-pin B2B expansion connector (which is on the Sense's separate camera/mic daughterboard / B2B header, not the base XIAO ESP32S3 carrier landing pattern — though we will verify against Seeed's official XIAO ESP32S3 DXF/OPL footprint during apply).

## Decisions

1. **Standard sequential pad numbering (`1`–`32`) for `ESP32-C6-DevKitC-1.kicad_mod`**
   - *Decision*: Number the 32 pads sequentially `1`–`32` in standard counter-clockwise DIP order: `1`–`16` down the left header (`J1`, top-to-bottom from USB/antenna end) and `17`–`32` up the right header (`J3`, bottom-to-top).
   - *Alternative*: `J1_1..J1_16` and `J3_1..J3_16`. Rejected because standard KiCad DIP/module symbols use numeric `1`–`N` pins, matching `Seeed_XIAO_ESP32S3` (`1`–`14`) and KiCad's `DIP-*` conventions.

2. **Hybrid thru-hole + `F.Cu` SMD pads for `Seeed_XIAO_ESP32S3.kicad_mod`**
   - *Decision*: Keep the 14 edge pads (`1`–`14`) as `thru_hole` (`1.7 mm` pad, `1.0 mm` drill) so the footprint supports both `2.54 mm` pin headers/sockets and direct soldering, and add the underside pads as `smd` pads on `F.Cu` and `F.Mask` (omitting `F.Paste` or documenting paste intent? Standard `F.Cu F.Mask` without `F.Paste` prevents accidental solder bridging when socketed, while allowing pogo-pin/hand-solder/via-in-pad access; if `F.Paste` is needed for reflow, it can be enabled per-board or included on `F.Paste` — we will check Seeed's official OPL `XIAO-ESP32S3` footprint convention during apply).
   - *Pad numbering for bottom pads*: Number bottom pads sequentially starting at `15` (or descriptive names like `BAT+`, `BAT-`, `RST`, `BOOT`, etc. — wait: KiCad supports either numeric `15..N` or alphanumeric pad names like `BAT+`, `BAT-`, `RST`, `MTMS`, `MTDO`, `MTDI`, `MTCK`, `GND`). Using clear alphanumeric names (`BAT+`, `BAT-`, `RST`, `BOOT`, etc.) or numeric `15..N` with matching pin names in `Custom:Seeed_XIAO_ESP32S3` ensures zero ambiguity; we will match Seeed Studio's official OPL KiCad footprint naming if available, otherwise use `15`–`N` with pin functions documented in `F.Fab`/symbol.

3. **Verify exact underside pad coordinates from Seeed Studio's official CAD/OPL source before editing**
   - *Decision*: During the apply phase, fetch Seeed Studio's official XIAO ESP32S3 mechanical DXF / OPL KiCad Library footprint so every bottom pad coordinate and size (`BAT+`/`BAT-` `2.50 × 1.10 mm` recommended carrier land, circular test pads `Ø1.70 mm` recommended land) is exact rather than estimated.

4. **Carrier PCB synchronization & trace-routing check**
   - *Decision*: Because adding `F.Cu` SMD pads under `U1` on `echelon_ex5s_controller.kicad_pcb` introduces exposed copper on `F.Cu` beneath the XIAO, verify that no existing `F.Cu` traces or vias pass through those pad keepouts, reroute any conflicting `F.Cu` segments onto `B.Cu` or around the pads if needed, and validate with `kicad-cli pcb drc` and `hardware/verify_trace_widths.ps1`.

## Risks / Trade-offs

- **[Risk] Existing `F.Cu` traces under `U1` on `echelon_ex5s_controller.kicad_pcb` collide with newly added `F.Cu` bottom pads** → Mitigation: Run `kicad-cli pcb drc` immediately after syncing the footprint and reroute any colliding `F.Cu` traces around the pads or to `B.Cu`.
- **[Risk] Exact underside pad count/coordinates vary between XIAO ESP32S3 revisions or Sense vs. base** → Mitigation: Verify against Seeed Studio's official XIAO ESP32S3 Wiki DXF / `OPL_Kicad_Library` before finalizing the `.kicad_mod` file.
