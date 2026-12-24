# Spec Delta

## ADDED Requirements

### Requirement: Silkscreen polarity and directional indicators on polarized capacitors and diodes
The controller carrier PCB (`hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`) and `Project_Footprints.pretty/` SHALL display unambiguous front-silkscreen (`F.SilkS`) polarity indicators on every polarized capacitor (`C5`, `C6`) and cathode indicators on every diode (`D3`), legible after soldering and clear of copper pads.

#### Scenario: Identifying polarity on radial electrolytic bulk capacitors
- **WHEN** `C5` (`+5V_MOTOR` / `GND`) and `C6` (`+5V_LOGIC` / `GND`) on `echelon_ex5s_controller.kicad_pcb` and `Project_Footprints.pretty/CP_Radial_D8.0mm_P3.50mm.kicad_mod` are inspected on `F.SilkS`
- **THEN** each displays a visible `+` polarity indicator on the positive (`Pad 1`) side outside the `8.0 mm` body circle, aligned to the positive net and clear of pads and neighboring footprints

#### Scenario: Identifying cathode orientation on the catch diode
- **WHEN** `D3` (`1N5819`, `D_DO-41_SOD81_P10.16mm_Horizontal`) on `echelon_ex5s_controller.kicad_pcb` and `Project_Footprints.pretty/D_DO-41_SOD81_P10.16mm_Horizontal.kicad_mod` is inspected on `F.SilkS`
- **THEN** the footprint displays a prominent cathode band/bar (`>= 0.25 mm` stroke width) at the cathode (`Pad 1`, `/+12V_SCREEN`) end matching its `180°` rotation and clearance-safe lead lines

#### Scenario: Excluding non-polarized ceramic capacitors
- **WHEN** non-polarized ceramic capacitors (`C7`, `C8`, `C9`, `C12`) on `echelon_ex5s_controller.kicad_pcb` are inspected
- **THEN** no polarity markings are required because they are bidirectional ceramic capacitors

### Requirement: Silkscreen orientation indicators on keyed ICs, transistors, and XH connectors
The controller carrier PCB (`hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`) and `Project_Footprints.pretty/` SHALL display unambiguous front-silkscreen (`F.SilkS`) Pin 1 markers on every IC, module, and transistor (`U1`, `U2`, `Q1`, `Q2`), and locking-tab indicators on the XH-style shrouded connectors (`J1`, `J2`, `J4`, `J5`, and `JST_XH_*`), remaining clear of pads and legible after component installation.

#### Scenario: Identifying Pin 1 and orientation on modules and semiconductors
- **WHEN** `U1` (`Seeed_XIAO_ESP32S3`), `U2` (`Adafruit_TB6612`), `Q1` (`SI4435DDY`, `SOIC-8`), and `Q2` (`BSS138`, `SOT-23`) are inspected on `F.SilkS`
- **THEN** each footprint includes a Pin 1 dot positioned outside the pad/body area near `Pad 1` (and `U1` retains its `USB-C` label on `F.SilkS`)

#### Scenario: Identifying locking-tab orientation on XH-style connectors
- **WHEN** `J1` (`1x09`), `J2` (`1x03`), `J4` (`1x02`), and `J5` (`1x02`) (and `JST_XH_*` library footprints) are inspected on `F.SilkS`
- **THEN** each displays an inward locking-tab bracket on its mating latch wall with no Pin 1 dot required: `J1` twin brackets on local `y = +3.4 mm` (left / inward), `J2` centered bracket on local `y = -2.35 mm` (right / inward, matching `PinHeader_1x03_P2.54mm_Vertical.kicad_mod`), `J4` centered bracket on local `y = -2.35 mm` (top / inward), and `J5` centered bracket on local `y = +3.4 mm` (left / board edge, matching `PinHeader_1x02_P2.54mm_Vertical.kicad_mod`); the non-XH `J3` regulator socket requires neither a dot nor a tab indicator
