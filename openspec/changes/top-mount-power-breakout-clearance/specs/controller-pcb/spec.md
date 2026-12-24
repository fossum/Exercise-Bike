# Spec Delta

## ADDED Requirements

### Requirement: Top-mount power breakout mechanical clearance over J3
The controller carrier PCB SHALL support top-side installation of the `38.0 mm × 32.0 mm` `ap63300_5v_breakout` module into `J3` (`1×4`, `2.54 mm`) with no bottom-side protrusion, by keeping tall through-hole components (`C5`, `C6` `470 µF` electrolytic capacitors, `BZ1` buzzer, and `U1` module/socket) clear of the breakout board's `38.0 mm × 32.0 mm` top-side footprint shadow and providing sufficient vertical clearance over any low-profile passives remaining underneath.

#### Scenario: Installing the 5V breakout on the top side of the carrier PCB
- **WHEN** the `ap63300_5v_breakout` (`38.0 mm × 32.0 mm`, `J1` header at `3.0 mm` from its bottom edge) is plugged into the top side of `J3` on `echelon_ex5s_controller` using a standard `2.54 mm` female socket header
- **THEN** no tall components (`C5`, `C6`, `BZ1`, `U1`) physically collide with the breakout PCB or its bottom solder joints, and the bottom of the carrier PCB remains flat for mounting in the original Echelon EX5S case
