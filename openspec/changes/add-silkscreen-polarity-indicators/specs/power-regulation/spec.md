# Spec Delta

## ADDED Requirements

### Requirement: Silkscreen directional and Pin 1 indicators on breakout diodes, IC, and header
The standalone AP63300 5V buck breakout PCB (`hardware/ap63300_breakout/ap63300_5v_breakout.kicad_pcb`) SHALL display unambiguous front-silkscreen (`F.SilkS`) body outlines and orientation indicators on every diode (`D1`, `D2`), the buck regulator IC (`U3`), and the `1×4` header (`J1`), clear of copper pads and legible after soldering.

#### Scenario: Identifying cathode orientation on reverse-polarity protection diode D1
- **WHEN** `D1` (`1N5822RLG`, `DO-201AD`) on `ap63300_5v_breakout.kicad_pcb` is inspected on `F.SilkS`
- **THEN** the footprint includes a silkscreen body outline, clearance-safe lead lines, and a prominent cathode band/bar (`>= 0.25 mm` stroke width) at the cathode (`Pad 1`, `/+12V_PROT`) end

#### Scenario: Identifying cathode orientation on rail-isolation diode D2
- **WHEN** `D2` (`1N5819-E3/54`, `DO-41`, rotated `90°`) on `ap63300_5v_breakout.kicad_pcb` is inspected on `F.SilkS`
- **THEN** the footprint includes a silkscreen body outline, clearance-safe lead lines, and a prominent cathode band/bar (`>= 0.25 mm` stroke width) at the cathode (`Pad 1`, `/VOUT_MCU`) end

#### Scenario: Identifying Pin 1 orientation on buck regulator U3 and header J1
- **WHEN** `U3` (`AP63300QWU-7`, `TSOT-23-6`) and `J1` (`Breakout_1x4`) on `ap63300_5v_breakout.kicad_pcb` are inspected on `F.SilkS`
- **THEN** `U3` displays a silkscreen body outline and a Pin 1 marker adjacent to `Pad 1` (`/FB`), and `J1` displays a footprint Pin 1 marker adjacent to `Pad 1` (`/VIN`)

#### Scenario: Excluding non-polarized passive components on the breakout
- **WHEN** non-polarized SMD ceramic capacitors (`C1`, `C2A`, `C2B`, `C3`, `C4`, `C10`, `C11`), resistors (`R1`–`R3`), and shielded inductor (`L1`) on `ap63300_5v_breakout.kicad_pcb` are inspected
- **THEN** no polarity markings are required because they are symmetric/bidirectional components
