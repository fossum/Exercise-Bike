# Spec Delta

## MODIFIED Requirements

### Requirement: Serial manual override and automatic resumption
The resistance controller SHALL accept `'f'`, `'r'`, and `'s'` commands over the `115200`-baud serial interface to disable automatic control and command the motor directly (`80%` speed for `'f'`/`'r'`, stopped for `'s'`), report the live ADC-mapped physical resistance level (`1..32`) and atomic cadence snapshot to both Echelon BLE and standard Fitness BLE while manual override is active, ignore unrecognized serial bytes, and automatically resume closed-loop control whenever the rotary encoder, an Echelon BLE `0xB1` command, or an FTMS Control Point resistance command (`0x04`, `0x05`, or `0x11`) sets a new resistance level.

#### Scenario: Taking manual control via serial command
- **WHEN** `'f'`, `'r'`, or `'s'` is received over serial
- **THEN** automatic closed-loop control is disabled, the motor is commanded directly with that mode at `80%` speed (or stopped for `'s'`), BLE telemetry (Echelon and Fitness BLE) reports the physical ADC-mapped resistance level, and a manual override message is logged

#### Scenario: Ignoring unrecognized serial input
- **WHEN** a serial character other than `'f'`, `'r'`, or `'s'` is received
- **THEN** automatic control state and motor output remain unchanged

#### Scenario: Resuming automatic control on encoder turn or BLE setpoint
- **WHEN** automatic control is disabled due to manual override and the rotary encoder, a valid Echelon BLE `0xB1` command, or an FTMS Control Point resistance command sets a level
- **THEN** the controller updates `targetADC` from the new level, re-enables automatic closed-loop control, and logs the new level and target ADC
