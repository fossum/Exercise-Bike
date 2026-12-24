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

### Requirement: Silkscreen Pin 1 and orientation indicators on keyed ICs, transistors, and headers
The controller carrier PCB (`hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`) and `Project_Footprints.pretty/` SHALL display unambiguous front-silkscreen (`F.SilkS`) Pin 1 or orientation markers on every IC, module, transistor (`U1`, `U2`, `Q1`, `Q2`), and pin header (`J1`–`J5`), remaining clear of pads and legible after component installation.

#### Scenario: Identifying Pin 1 and orientation on modules and semiconductors
- **WHEN** `U1` (`Seeed_XIAO_ESP32S3`), `U2` (`Adafruit_TB6612`), `Q1` (`SI4435DDY`, `SOIC-8`), and `Q2` (`BSS138`, `SOT-23`) are inspected on `F.SilkS`
- **THEN** each footprint includes a Pin 1 marker (dot, triangle, or notch) positioned outside the pad/body area near `Pad 1` (and `U1` marks the USB-C end on `F.SilkS`)

#### Scenario: Identifying Pin 1 on vertical harness and module headers
- **WHEN** `J1` (`1x09`), `J2` (`1x03`), `J3` (`1x04`), `J4` (`1x02`), and `J5` (`1x02`) are inspected on `F.SilkS`
- **THEN** each header footprint includes a visible Pin 1 marker outside its body outline adjacent to `Pad 1`
