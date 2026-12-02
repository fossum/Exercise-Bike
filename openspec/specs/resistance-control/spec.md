# resistance-control Specification

## Purpose

Coordinates the potentiometer, motor driver, rotary encoder, cadence sensor, Echelon BLE peripheral, and serial interface into a closed-loop exercise bike resistance controller with startup position sync, manual serial override, BLE target synchronization, hard software travel limits, and status telemetry.

## Requirements

### Requirement: Startup position synchronization
The resistance controller SHALL read the current physical potentiometer position at startup, clamp it to the safe operating window (`400..1920` raw ADC), map it linearly to a discrete resistance level (`1..32`), synchronize the encoder level to that initial level, initialize `targetADC` to the clamped physical ADC position (so integer `map()` quantization does not cause unintended motor movement on boot before the encoder or BLE sets a new level), and clear the initial encoder change event.

#### Scenario: Booting with potentiometer mid-travel
- **WHEN** the controller boots while the potentiometer reads `1700` raw ADC
- **THEN** the controller sets the initial resistance level to the corresponding mapped value in `1..32`, sets `targetADC` to `1700` (keeping the motor stationary at boot), clears the pending change flag, and logs the startup banner with initial level, pot ADC, and target ADC

#### Scenario: Booting with potentiometer outside safe window
- **WHEN** the controller boots while the potentiometer reads below `400` or above `1920` raw ADC
- **THEN** the startup mapping clamps the reading to `400` (level `1`) or `1920` (level `32`) respectively

### Requirement: Closed-loop level-to-position control
The resistance controller SHALL map resistance levels `1..32` linearly to target ADC positions `400..1920` and evaluate position error (`targetADC - adc`) on a `10 ms` control loop when automatic control is active, driving the motor at `80%` speed toward the target and stopping within a `+/- 25` ADC deadband.

#### Scenario: Driving forward toward a higher resistance level
- **WHEN** automatic control is active, `targetADC - adc > 25`, and `adc < 1920`
- **THEN** the controller drives the motor `Forward` at `80%` speed to increase the potentiometer ADC reading

#### Scenario: Driving reverse toward a lower resistance level
- **WHEN** automatic control is active, `targetADC - adc < -25`, and `adc > 400`
- **THEN** the controller drives the motor `Reverse` at `80%` speed to decrease the potentiometer ADC reading

#### Scenario: Stopping inside the deadband window
- **WHEN** automatic control is active and `|targetADC - adc| <= 25`
- **THEN** the controller stops the motor to prevent oscillation and hunting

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

### Requirement: Hard software travel limits
The resistance controller SHALL enforce hard software end-stops immediately after sampling the potentiometer (before BLE processing or serial logging) in both automatic and manual modes by stopping the motor and logging an unconditional limit warning whenever the motor is running `Forward` at `adc >= 1920` or running `Reverse` at `adc <= 400`.

#### Scenario: Stopping at the maximum safe ADC limit
- **WHEN** the motor is running `Forward` (in either automatic or manual mode) and the potentiometer reading reaches `>= 1920`
- **THEN** the controller immediately stops the motor and logs a maximum-limit warning

#### Scenario: Stopping at the minimum safe ADC limit
- **WHEN** the motor is running `Reverse` (in either automatic or manual mode) and the potentiometer reading reaches `<= 400`
- **THEN** the controller immediately stops the motor and logs a minimum-limit warning

### Requirement: Configurable periodic serial telemetry
When `ENABLE_POT_MOTOR_LOGS` is enabled (`1`), the resistance controller SHALL emit a formatted status line over serial every `200 ms` reporting the current resistance level (`1..32`), target ADC, measured potentiometer ADC, and active motor mode character (`f`, `r`, or `s`), while continuing to run the control loop every `10 ms`. When `ENABLE_POT_MOTOR_LOGS` is `0` (default), periodic `200 ms` lines SHALL be muted so BLE logs remain readable, while startup, level-change, manual-override, and hard safety-limit logs remain enabled.

#### Scenario: Emitting periodic telemetry when enabled
- **WHEN** `ENABLE_POT_MOTOR_LOGS` is `1` and `200 ms` or more has elapsed since the previous status printout
- **THEN** the controller prints the current level, target ADC, measured pot ADC, and motor mode character over serial

### Requirement: Motor safety lockdown during OTA mode
While Wi-Fi OTA mode is active (`ConnectingWifi`, `Ready`, or `Updating`), the resistance controller SHALL immediately stop the motor, disable automatic resistance control, cancel active FTMS ERG/Simulation mode, and ignore rotary encoder, BLE resistance, and serial motor drive commands, resynchronizing to the physical potentiometer position upon exiting OTA mode.

#### Scenario: Entering OTA mode stops the motor and cancels ERG or simulation control
- **WHEN** OTA mode becomes active while the motor is running or automatic/FTMS ERG/Simulation control is enabled
- **THEN** the controller immediately stops the motor, disables automatic control, and cancels active FTMS ERG/Simulation mode

#### Scenario: Ignoring motor and resistance inputs while OTA mode is active
- **WHEN** a rotary encoder movement, Echelon `0xB1` command, FTMS Control Point resistance command (`0x04`, `0x05`, `0x11`), or serial `'f'`/`'r'` command arrives while OTA mode is active
- **THEN** the motor remains stopped and no motor drive or target resistance movement occurs

#### Scenario: Resynchronizing physical position upon exiting OTA mode without reboot
- **WHEN** OTA mode exits to `Idle` due to cancel, Wi-Fi timeout, inactivity timeout, or OTA error
- **THEN** the controller reads the current potentiometer ADC, clamps it to `400..1920`, updates the encoder level and `targetADC` to that clamped physical position, clears any pending encoder change event, and keeps the motor stationary until a new control command is received
