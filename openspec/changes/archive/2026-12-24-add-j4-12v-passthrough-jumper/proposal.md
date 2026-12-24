# Proposal

## Why

The controller carrier PCB currently powers `J4` (`Screen_12V_2Pin`, Pin 1 = `+12V_SCREEN`) exclusively through the high-side P-MOSFET soft-start load switch (`Q1`, `Q2`, `R4`–`R7`, `C12`). Supporting an always-on `12 V` passthrough to `J4` via a solder bridge (`JP2`) gives builders a simple, reversible hardware bypass—matching the existing `JP1` 3-pin regulator fallback pattern—for setups that want unswitched `12 V` display power or choose not to populate the `Q1`/`Q2` load-switch stage.

## What Changes

- Add an open-by-default 2-pad solder bridge jumper **`JP2`** (`Project_Footprints:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm`, matching `JP1`) in `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch` and `.kicad_pcb` connecting **`/+12V_RAW`** (Pad 1) to **`/+12V_SCREEN`** (Pad 2).
- Route the `+12V_RAW -> JP2 -> +12V_SCREEN -> J4` bypass path with **`>= 1.5 mm`** copper width on `1 oz` copper, kept isolated from analog and sensor signals (`POT_WIPER`, `ENC_A`/`ENC_B`, `CADENCE`).
- Add a clear front-silkscreen (`F.SilkS`) label on `JP2` (e.g., `12V BYPASS` / `JP2`) indicating it is open by default and bridges `12 V` directly to `J4`.
- Update `hardware/verify_trace_widths.ps1` to verify the new high-current bypass paths (`J1.8 -> JP2.1` and `JP2.2 -> J4.1`) at `>= 1.5 mm`.
- Update BOM and hardware documentation (`hardware/BOM.csv`, `docs/hardware_design.md`, `docs/pinouts.md`) to document `JP2`.

## Capabilities

### New Capabilities
<!-- None; this extends the existing controller-pcb capability. -->

### Modified Capabilities
- `controller-pcb`: Add a requirement for the open-by-default `JP2` solder bridge providing optional unswitched `+12V_RAW` passthrough to `J4` Pin 1 (`+12V_SCREEN`), including `>= 1.5 mm` bypass routing and BOM/doc coverage.

## Impact

- Affected hardware files:
  - `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch`
  - `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`
  - `hardware/verify_trace_widths.ps1`
- Affected documentation:
  - `hardware/BOM.csv`
  - `docs/hardware_design.md`
  - `docs/pinouts.md`
  - `openspec/specs/controller-pcb/spec.md`
- No firmware changes are required (`screen-power-control` continues driving `D7`/`GPIO 44` safely whether `JP2` is open or bridged).
