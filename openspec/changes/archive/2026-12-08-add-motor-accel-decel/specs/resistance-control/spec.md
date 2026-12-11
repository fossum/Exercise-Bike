## MODIFIED Requirements

### Requirement: Closed-loop level-to-position control
The resistance controller SHALL map resistance levels `1..32` linearly to target ADC positions `400..1920` and evaluate position error (`targetADC - adc`) on a `10 ms` control loop when automatic control is active, driving the motor toward the target using ramped PWM speeds (`35%..80%`) with asymmetric deadband hysteresis (`30` ADC counts to start, `15` ADC counts to stop).

#### Scenario: Driving forward toward a higher resistance level
- **WHEN** automatic control is active, `targetADC - adc > 30` (or `> 15` while already moving `Forward`), and `adc < 1920`
- **THEN** the controller drives the motor `Forward` according to the ramped `35%..80%` speed profile to increase the potentiometer ADC reading

#### Scenario: Driving reverse toward a lower resistance level
- **WHEN** automatic control is active, `targetADC - adc < -30` (or `< -15` while already moving `Reverse`), and `adc > 400`
- **THEN** the controller drives the motor `Reverse` according to the ramped `35%..80%` speed profile to decrease the potentiometer ADC reading

#### Scenario: Stopping inside the deadband window
- **WHEN** automatic control is active and `|targetADC - adc| <= 15` (or `<= 30` while already stopped)
- **THEN** the controller stops the motor and holds it stationary to prevent oscillation and hunting

## ADDED Requirements

### Requirement: Ramped acceleration, deceleration, and anti-chatter settling
In automatic control mode, the resistance controller SHALL soft-start from `35%` to `80%` over `250 ms`, decelerate linearly inside `120` ADC counts of target (rate-limited over `150 ms`), enforce a `150 ms` post-stop settle cooldown (cleared immediately when the target resistance level changes), and pause `50 ms` at `Stopped` when reversing direction, while bypassing deceleration immediately on hard travel limits, OTA lockdown, safety faults, or manual `'s'` override.

#### Scenario: Accelerating smoothly from rest toward a distant target
- **WHEN** automatic control starts moving from `Stopped` (and settled) with `|targetADC - adc| > 120`
- **THEN** the controller starts at `35%` speed and ramps smoothly upward over `250 ms` toward `80%`

#### Scenario: Decelerating smoothly inside the approach window
- **WHEN** the motor approaches `targetADC` inside `120` ADC counts above the `15`-ADC stop deadband
- **THEN** the controller tapers speed linearly with remaining distance down toward `35%`, rate-limited at a `150 ms` full-span deceleration rate

#### Scenario: Clearing settle cooldown immediately when a new target is commanded
- **WHEN** the motor is within the `150 ms` post-stop settle cooldown and a new resistance level sets `targetADC` outside `+/- 30` ADC counts
- **THEN** the controller clears the settle cooldown immediately and begins accelerating toward the new target

#### Scenario: Safe direction reversal through Stopped
- **WHEN** the motor is running in one direction and `targetADC` moves beyond the opposite-direction start deadband (`+/- 30` ADC counts)
- **THEN** the controller stops for a `50 ms` zero-crossing pause before accelerating from `35%` in the opposite direction

#### Scenario: Immediate ramp bypass at hard travel limits or safety lockdown
- **WHEN** `adc >= 1920` while running `Forward`, `adc <= 400` while running `Reverse`, OTA mode becomes active, a safety fault triggers, or manual `'s'` is received
- **THEN** the controller bypasses deceleration ramping, stops the motor immediately, and resets the motion ramp state

### Requirement: Motion profile serial diagnostics
The resistance controller SHALL include the `millis()` timestamp and active commanded motor speed percentage in motor state-transition and live motion progress serial logs, as well as the on-demand `'?'` diagnostic status line, without enabling the `200 ms` periodic stream by default.

#### Scenario: Reporting speed and timestamp on motor transitions and progress
- **WHEN** the motor transitions state (e.g., `s -> f`, `f -> s`) or emits a periodic live-motion progress update while running in automatic mode
- **THEN** the serial log line includes the `millis()` timestamp and current commanded speed percentage alongside level, potentiometer ADC, target ADC, and error
