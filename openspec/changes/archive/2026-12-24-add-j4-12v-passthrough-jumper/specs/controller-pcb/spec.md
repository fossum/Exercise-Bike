# Spec Delta

## ADDED Requirements

### Requirement: Optional unswitched 12V passthrough to J4 via solder bridge
The controller carrier PCB (`hardware/echelon_ex5s_controller/`) SHALL include an open-by-default 2-pad solder bridge jumper (`JP2`, `SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm`) between `/+12V_RAW` (Pad 1) and `/+12V_SCREEN` (Pad 2) so `J4` Pin 1 can receive unswitched `+12V` passthrough power when `JP2` is bridged, routed with `>= 1.5 mm` copper on `1 oz` copper and documented in the BOM and hardware docs.

#### Scenario: Normal switched 12V operation with JP2 open
- **WHEN** `JP2` is left open (factory default) and `Q1`/`Q2` load-switch components are populated
- **THEN** `+12V_RAW` does not bypass `Q1`, and `J4` Pin 1 (`+12V_SCREEN`) remains under firmware soft-start and standby control via `D7`/`GPIO 44`

#### Scenario: Always-on 12V passthrough with JP2 bridged
- **WHEN** `JP2` is solder-bridged connecting Pad 1 (`/+12V_RAW`) to Pad 2 (`/+12V_SCREEN`)
- **THEN** `J4` Pin 1 receives direct unswitched `+12V` passthrough power from `J1` Pin 8 regardless of `D7`/`GPIO 44` state or whether `Q1`, `Q2`, `R4`–`R7`, and `C12` are populated

#### Scenario: High-current copper width and documentation compliance
- **WHEN** `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`, `hardware/verify_trace_widths.ps1`, `hardware/BOM.csv`, `docs/hardware_design.md`, and `docs/pinouts.md` are inspected
- **THEN** the `J1.8 -> JP2.1` and `JP2.2 -> J4.1` bypass paths use `>= 1.5 mm` copper width isolated from analog/sensor traces, and `JP2` is clearly labeled on `F.SilkS` and documented with its default-open state and bypass behavior
