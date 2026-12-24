# Design

## Context

See `proposal.md` for motivation and scope. On `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`:
- `JP1` already establishes the repo convention for an open-by-default 2-pad solder bridge using `Project_Footprints:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm`.
- `Q1` (`SI4435DDY`, `SOIC-8`) sits at `(154.0, 113.0)` with:
  - Pads 1–3 (`/+12V_RAW`) on the left at `(151.525, 111.095–113.635)`
  - Pads 5–8 (`/+12V_SCREEN`) on the right at `(156.475, 111.095–114.905)`
- `J4` (`Screen_12V_2Pin`) sits at `(159.0, 120.6)` with Pin 1 (`/+12V_SCREEN`) at `(157.73, 120.6)`.
- `D3` (`1N5819`) sits at `(149.0, 121.2)` with Pad 1 (`/+12V_SCREEN`) at `(154.08, 121.2)`.
- `J1` Pin 8 (`/+12V_RAW`) routes along `B.Cu` at `y = 110.8` (`1.5 mm` wide) up to the via at `(149.7, 110.8)` feeding `Q1` source on `F.Cu` (`1.5 mm` wide).

## Goals / Non-Goals

**Goals:**
- Reuse `Project_Footprints:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm` for `JP2` (zero new footprints required).
- Keep `JP2` completely open by default so normal switched `12 V` behavior is unchanged.
- Provide full `>= 1.5 mm` copper routing on both sides of `JP2` (`/+12V_RAW -> JP2.1` and `JP2.2 -> /+12V_SCREEN`) to match the existing `3 A` continuous rating of `J4`.
- Ensure bridging `JP2` is safe both when `Q1` is DNP and when `Q1` is populated.

**Non-Goals:**
- Changing the `Q1`/`Q2`/`R4`–`R7`/`C12`/`D3` load-switch topology.
- Modifying firmware (`screen-power-control`).
- Modifying `ap63300_5v_breakout`.

## Decisions

### 1. Place `JP2` directly adjacent to `Q1` / `/+12V_RAW`↔`/+12V_SCREEN`
- **Choice**: Place `JP2` right next to `Q1` (for example, centered near `(154.0, 117.3)` below `Q1`'s courtyard ending at `y = 115.7`, above `D3` courtyard at `y = 119.4` and `12V SCR +/-` label at `159.0, 117.2`, or rotated vertically/horizontally to align cleanly with `Q1`'s left `/+12V_RAW` and right `/+12V_SCREEN` rails).
  - Pad 1 (`/+12V_RAW`) connects directly to the `1.5 mm` `/+12V_RAW` rail from `J1.8` / via `(149.7, 112.4)` or `Q1` source.
  - Pad 2 (`/+12V_SCREEN`) connects directly to the `1.5 mm` `/+12V_SCREEN` rail between `Q1` drain and `J4.1`.
- **Rationale**: Minimizes extra high-current copper length, keeps the `12 V` bypass well away from analog/sensor signals (`POT_WIPER`, `ENC_A`/`ENC_B`, `CADENCE`), and sits right next to the part it bypasses (`Q1`) so builders immediately understand its role.
- **Alternative considered**: Adding a 2-pin header + shunt jumper (`0.1"`). Rejected because the user specifically requested a solder bridge, and a vertical pin header would add unnecessary height and footprint area near `J4`/`D3`/`H4`.

### 2. Schematic and electrical safety
- **Choice**: Add `JP2` (`Jumper:SolderJumper_2_Open`, matching `JP1`) in `echelon_ex5s_controller.kicad_sch` directly across `/+12V_RAW` and `/+12V_SCREEN`.
- **Rationale**: If `Q1` is populated and `JP2` is bridged, `Q1` source and drain are simply shorted together with no reverse-current hazard (even if `D7`/`GPIO 44` drives `Q1` on, it merely places `R_DS(on)` in parallel with the solder bridge). If `Q1` is unpopulated, `D3` still clamps inductive turn-off spikes on the display harness if populated.

### 3. Silkscreen labeling and trace-width verification
- **Choice**: Label `JP2` clearly on `F.SilkS` (e.g., `12V BYPASS` or `JP2 12V` at `>= 0.8 mm` text height so it adds no `text_height` DRC warning) and add both `J1.8 -> JP2.1` (`/+12V_RAW`) and `JP2.2 -> J4.1` (`/+12V_SCREEN`) to `hardware/verify_trace_widths.ps1`.
- **Rationale**: Ensures end-to-end `>= 1.5 mm` verification stays enforced and prevents accidental bridging during assembly.

## Risks / Trade-offs

- **Current capacity of a `1.3 mm`-gap solder bridge** → For `3 A` continuous display loads, users bridging `JP2` should lay a solid fillet of solder across both `1.0 × 1.5 mm` pads (documented in `docs/hardware_design.md`).
- **Tight layout between `Q1` (`y = 115.7`), `D3` (`y = 119.4`), and `J4` (`x = 156.27`)** → Verify exact placement with `kicad-cli pcb drc` (`0` new `silk_overlap`, `0` clearance violations, `0` unconnected items).
- **Accidental always-on display** → Clearly label `JP2` as open by default and document that bridging it bypasses firmware standby cutoff (`D7`/`GPIO 44`).
