# Spec Delta

## ADDED Requirements

### Requirement: Non-overlapping front silkscreen text and graphics
All front-silkscreen (`F.SilkS`) reference designators, connector/jumper labels, polarity markings, and component outlines on `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` SHALL NOT overlap each other, maintaining at least the board setup minimum silkscreen clearance (`0.10 mm`) with zero `silk_overlap` DRC violations.

#### Scenario: Verifying zero silkscreen-to-silkscreen overlaps via KiCad DRC
- **WHEN** `kicad-cli pcb drc` is run on `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`
- **THEN** the DRC report contains `0` `silk_overlap` violations across all `F.SilkS` reference designators, `gr_text` labels (`1:VIN 2:GND 3:5V 4:MCU`, `12V BYPASS`, `12V SCR +/-`), and footprint outlines (`BZ1`, `C5`, `C6`, `J3`, `JP2`)

#### Scenario: Verifying silkscreen legibility in top-side 3D render
- **WHEN** `kicad-cli pcb render --side top` is inspected visually
- **THEN** every reference designator (`J3`, `JP2`, `C6`) and functional label (`1:VIN 2:GND 3:5V 4:MCU`, `12V BYPASS`, `12V SCR +/-`) is unobstructed by adjacent silkscreen text or component outlines
