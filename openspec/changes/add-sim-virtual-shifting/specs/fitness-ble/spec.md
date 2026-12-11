## MODIFIED Requirements

### Requirement: FTMS Control Point resistance control modes
The fitness BLE subsystem SHALL process FTMS Control Point (`0x2AD9`) writes on the main loop via a non-blocking queue, indicate Response Code (`0x80`), require Request Control (`0x00`) for mutating opcodes (`0x05` otherwise), notify Status (`0x2ADA`), and support `Request Control (0x00)`, `Reset (0x01)`, `Start/Resume (0x07)`, `Stop/Pause (0x08)`, `Set Target Resistance (0x04)`, `Set Target Power (0x05)` (ERG), and `Set Indoor Bike Simulation (0x11)` with active virtual gear offset (`clamp(baseLevel + offset, 1, 32)`).

#### Scenario: Rejecting target command before Request Control
- **WHEN** a client writes `Set Target Resistance Level (0x04)` before sending `Request Control (0x00)`
- **THEN** the controller responds on `0x2AD9` with `[0x80, 0x04, 0x05]` (`Control Not Permitted`) and does not alter target resistance

#### Scenario: Setting target resistance level via FTMS
- **WHEN** a client with control writes `Set Target Resistance Level (0x04)` for level `20`
- **THEN** the controller invokes the target-resistance callback with `20`, indicates `[0x80, 0x04, 0x01]` (`Success`) on `0x2AD9`, and notifies `Target Resistance Level Changed (0x07)` on `0x2ADA`

#### Scenario: Dynamic resistance adjustment in ERG mode
- **WHEN** a client with control writes `Set Target Power (0x05)` for `200 W` and the rider's cadence subsequently drops from `90 RPM` to `70 RPM`
- **THEN** the controller recomputes the resistance level required to produce approximately `200 W` at `70 RPM`, raises the target resistance level within `1..32`, and invokes the target-resistance callback

#### Scenario: Mapping Zwift simulation grade to resistance level
- **WHEN** a client with control writes `Set Indoor Bike Simulation Parameters (0x11)` with a steeper positive grade (e.g., `+6.00%` vs `0.00%`)
- **THEN** the controller maps the higher grade to a correspondingly higher resistance level in `1..32` (with any active virtual gear offset applied and clamped to `1..32`), invokes the target-resistance callback, and indicates `[0x80, 0x11, 0x01]` (`Success`) on `0x2AD9`

#### Scenario: Rejecting unsupported or malformed Control Point opcodes
- **WHEN** a client writes an unsupported opcode or a truncated payload for a known opcode
- **THEN** the controller indicates `[0x80, opcode, 0x02]` (`Op Code Not Supported`) or `[0x80, opcode, 0x03]` (`Invalid Parameter`) without modifying resistance state

## ADDED Requirements

### Requirement: Virtual shifting offset during FTMS Simulation mode
During active FTMS Simulation mode, physical encoder turns SHALL update a virtual gear offset (`clamp(newLevel, 1, 32) - baseLevel`) without exiting Simulation mode, notify `Target Resistance Level Changed (0x07)` on `0x2ADA`, and keep `0x2AD2`/`0x2A63` telemetry computed from the shifted level (`1..32`). Physical turns in ERG mode SHALL still cancel ERG, and mode switches, Reset/Stop, owner/last disconnect, Echelon, manual serial, or OTA SHALL reset the offset to `0`.

#### Scenario: Shifting up via physical knob persists across subsequent simulation updates
- **WHEN** Simulation mode is active at a flat grade mapping to base level `9` and the rider turns the physical encoder up to level `13` (offset `+4`)
- **THEN** subsequent flat `0x11` frames remain at effective level `13`, and a steeper grade mapping to base level `15` moves to effective level `19`

#### Scenario: Shifted resistance level flows into Zwift telemetry and power estimation
- **WHEN** the rider shifts resistance via the physical encoder from base level `9` to effective level `13` while pedaling at `80 RPM`
- **THEN** the controller notifies `Target Resistance Level Changed (0x07)` with `130` (`13.0`) on `0x2ADA`, reports resistance `13` in `0x2AD2`, and computes power in `0x2AD2` and `0x2A63` using level `13` at `80 RPM`

#### Scenario: Clamping at resistance bounds avoids dead clicks
- **WHEN** base level is `30` with offset `+5` (clamped at effective level `32`) and the rider turns the physical encoder down one click to `31`
- **THEN** the virtual gear offset immediately recalibrates to `+1` (`31 - 30`) so every click down reduces resistance without dead clicks

#### Scenario: Physical knob still cancels ERG mode
- **WHEN** ERG (`Set Target Power`) mode is active and the rider turns the physical encoder
- **THEN** ERG mode exits to manual level control and the virtual gear offset is `0`

#### Scenario: Resetting virtual shift offset on session or mode change
- **WHEN** FTMS `Reset (0x01)`, `Stop/Pause (0x08)`, `Set Target Resistance (0x04)`, `Set Target Power (0x05)`, control-owner/last-client disconnect, Echelon `0xB1`, manual serial override, or OTA lockdown occurs while a virtual gear offset is active
- **THEN** the virtual gear offset resets to `0`
