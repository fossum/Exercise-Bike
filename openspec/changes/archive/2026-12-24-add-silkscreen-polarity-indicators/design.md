# Design

## Context

See `proposal.md` for motivation and affected files. A complete audit of every footprint on both PCBs shows:

- **`hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` (28 footprints)**:
  - Polarized capacitors: `C5` (`/+5V_MOTOR`), `C6` (`/+5V_LOGIC`) — `CP_Radial_D8.0mm_P3.50mm`, currently unmarked `F.SilkS` circle.
  - Diode: `D3` (`1N5819`, rotated `180°`, Pad 1 = `/+12V_SCREEN`) — currently thin `0.15 mm` single bar, no lead lines.
  - ICs / modules / transistors:
    - `U1` (`Seeed_XIAO_ESP32S3`) — plain `F.SilkS` rectangle; USB-C end only on `F.Fab`.
    - `U2` (`Adafruit_TB6612`, rotated `180°`) — plain `F.SilkS` rectangle; no Pin 1 (`VM`) mark.
    - `Q1` (`SI4435DDY`, `SOIC-8`) — plain `F.SilkS` rectangle; no Pin 1 dot.
    - `Q2` (`BSS138`, `SOT-23`) — plain `F.SilkS` rectangle; no Pin 1 dot.
  - Connectors / headers: `J1` (`1x09`), `J2` (`1x03`), `J3` (`1x04`), `J4` (`1x02`), `J5` (`1x02`) — plain `F.SilkS` rectangles; no Pin 1 dot/triangle.
  - Non-polarized / symmetric (excluded): `C7`, `C8`, `C9`, `C12`, `R4`–`R9`, `BZ1` (passive piezo), `JP1`, `H1`–`H4`.
- **`hardware/ap63300_breakout/ap63300_5v_breakout.kicad_pcb` (18 footprints)**:
  - Diodes:
    - `D1` (`1N5822RLG`, `DO-201AD`, Pad 1 = `/+12V_PROT`) — **no** `F.SilkS` graphics.
    - `D2` (`1N5819-E3/54`, `DO-41`, rotated `90°`, Pad 1 = `/VOUT_MCU`) — **no** `F.SilkS` graphics.
  - IC: `U3` (`AP63300QWU-7`, `TSOT-23-6`, Pad 1 = `/FB`) — **no** `F.SilkS` graphics.
  - Connector: `J1` (`Breakout_1x4`, Pad 1 = `/VIN`) — **no** `F.SilkS` footprint graphics.
  - Non-polarized / symmetric (excluded): `C1`, `C2A`, `C2B`, `C3`, `C4`, `C10`, `C11`, `R1`–`R3`, `L1` (`SRR1260`), `TP1`–`TP3`.

## Goals / Non-Goals

**Goals:**
- Embed every orientation/polarity/Pin 1 indicator inside its footprint on `F.SilkS` (and update `Project_Footprints.pretty/` to stay in sync) so indicators move/rotate with parts.
- Keep all indicators legible **after soldering** (placed outside component bodies/courtyards where parts obscure the interior) and clear of exposed copper pads.
- Use consistent geometry: `+` (`fp_line` cross) for polarized capacitors, `>= 0.25 mm` cathode bar + lead lines for axial diodes, and filled silkscreen dot/circle (`0.35–0.5 mm` diameter) or triangle for Pin 1 on ICs, transistors, modules, and headers.

**Non-Goals:**
- Adding polarity markers to non-polarized ceramic capacitors, resistors, shielded inductor `L1`, passive piezo `BZ1`, jumper `JP1`, mounting holes, or test points.
- Changing copper traces, netlists, pad positions, schematics, or BOM entries.
- Adding bottom-layer (`B.SilkS`) indicators.

## Decisions

### 1. Footprint-owned `F.SilkS` primitives
- **Choice**: Place all graphics inside each footprint definition in `.kicad_pcb` and matching `Project_Footprints.pretty/*.kicad_mod` files.
- **Rationale**: Prevents drift when parts are moved or rotated.
- **Alternative considered**: Loose board-level `gr_text`/`gr_line` markers — rejected because they desynchronize easily.

### 2. Polarized radial electrolytic capacitors (`C5`, `C6`)
- **Choice**: Add a crisp `+` symbol built from two orthogonal `fp_line` segments (`0.15 mm` width, `~1.0 mm` span) on the `Pad 1` (positive) side **outside** the `r = 4.0 mm` body circle on `F.SilkS`, verifying clearance from neighboring pads (`J3`, `C7`) and reference labels.
- **Rationale**: An `8.0 mm` electrolytic can covers anything inside `r = 4.0 mm` once soldered; external `+` guarantees post-solder readability.

### 3. Axial diodes (`D1`, `D2`, `D3`)
- **Choice**: Standardize on `F.SilkS` body rectangle (`F.Fab ± 0.12 mm`), clearance-safe lead lines stopping `>= 0.35 mm` outside each pad, and a prominent cathode band/bar (`>= 0.25 mm` stroke width) at the `Pad 1` (cathode) end (`x = -1.8` for `DO-41`, `x = -3.6` for `DO-201AD`).
- **Rationale**: Matches standard KiCad THT diode conventions and makes reverse-insertion errors immediately obvious.

### 4. Keyed ICs, modules, transistors, and headers (`U1`, `U2`, `U3`, `Q1`, `Q2`, controller `J1`–`J5`, breakout `J1`)
- **Choice**: Add a `F.SilkS` Pin 1 marker (small filled circle / thick dot or chevron) outside the body outline adjacent to `Pad 1`, plus:
  - `U1` (`Seeed_XIAO_ESP32S3`): duplicate/mark the USB-C end edge cue on `F.SilkS` so board orientation is visible even before soldering pin headers.
  - `U3` (`AP63300QWU-7`, `TSOT-23-6`): add body rectangle on `F.SilkS` (`F.Fab ± 0.12 mm`) alongside the Pin 1 dot adjacent to `/FB`.
  - Breakout `J1` (`Breakout_1x4`): add a Pin 1 dot/chevron adjacent to `Pad 1` (`/VIN`) without overlapping the existing `VIN GND 5V MCU` silkscreen legend.
- **Rationale**: Eliminates the most common hand-assembly mistakes (reversed SOIC-8/TSOT-23-6/SOT-23/module or Pin 1 confusion on vertical headers).

## Risks / Trade-offs

- **Silkscreen collisions on dense areas** (around `Q1`/`Q2`, `U3`, `J3`/`C5`/`C6`) → Inspect clearances against adjacent pads, board edges, and `Reference` text; nudge marker positions slightly outward where needed without hiding under the body.
- **Silkscreen-on-pad DRC warnings** → Keep `>= 0.2 mm` gap between all `F.SilkS` ink and exposed copper/mask openings.
- **Library vs. embedded drift** → Update both `Project_Footprints.pretty/*.kicad_mod` and embedded footprints in `echelon_ex5s_controller.kicad_pcb`.
