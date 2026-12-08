# screen-power-control Specification

## Purpose

Controls the exercise bike's switched `12 V` screen power rail via a dedicated microcontroller GPIO, keeping the display powered while active and automatically disabling the rail after a configurable extended inactivity standby timeout.

## Requirements

### Requirement: Switched screen power GPIO initialization and polarity
The screen power controller SHALL drive a single digital output pin (or operate as a safe no-op when configured with pin `-1`), support configurable active-high (default) or active-low polarity, configure the pin as an output on initialization, and energize the screen output immediately when initialized in the awake state.

#### Scenario: Initializing an active-high screen power pin on boot
- **WHEN** the screen power controller is configured with a valid GPIO pin and `activeHigh = true` and initialized at boot
- **THEN** the pin is configured as `OUTPUT`, driven `HIGH`, and the screen power state reports powered on

#### Scenario: Inverting output logic for active-low hardware
- **WHEN** the screen power controller is configured with `activeHigh = false` and transitions from powered on to standby powered off
- **THEN** the controller writes `LOW` when powered on and `HIGH` when powered off

#### Scenario: Operating safely when unwired
- **WHEN** the screen power controller is configured with pin `-1`
- **THEN** initialization and updates track logical awake/standby power state without issuing any pin-mode or digital hardware writes

### Requirement: Suppress redundant screen power GPIO writes
After writing the initial powered-on output unconditionally during initialization, the screen power controller SHALL skip invoking the hardware digital writer whenever an update resolves to the same physical pin level as the previously written output.

#### Scenario: Skipping redundant writes while remaining awake or in standby
- **WHEN** the screen power controller updates across consecutive ticks without changing between powered-on and standby states
- **THEN** the hardware digital writer is invoked zero additional times until a state transition occurs

#### Scenario: Writing immediately on awake-to-standby and standby-to-awake transitions
- **WHEN** the screen power controller transitions from awake to standby and later wakes back to awake
- **THEN** the hardware digital writer is invoked exactly once for the power-off transition and once for the power-on transition

### Requirement: Extended screen standby timeout independent of FrameLed
The screen power controller SHALL turn off the switched `12 V` screen output after a configurable inactivity timeout (default `600000 ms` / 10 minutes) that operates independently of the shorter `60000 ms` frame status LED standby timeout, and SHALL stay continuously powered on when the timeout is configured to `0`.

#### Scenario: Staying powered during a brief pause after FrameLed enters standby
- **WHEN** no activity occurs for `120000 ms` (2 minutes, past the `60000 ms` frame LED standby timeout) with the default `600000 ms` screen standby timeout
- **THEN** the switched `12 V` screen output remains powered on

#### Scenario: Cutting screen power when the extended standby timeout elapses
- **WHEN** no activity occurs for `600000 ms` with the default screen standby timeout
- **THEN** the screen power controller transitions to standby and drives the switch control pin to its off level

#### Scenario: Disabling automatic screen shutdown when timeout is zero
- **WHEN** the screen standby timeout is configured to `0` and the bike remains idle indefinitely
- **THEN** the screen power controller never transitions to standby and keeps the screen output powered on

### Requirement: Shared workout activity and wake triggers
The screen power controller SHALL refresh its inactivity timer and immediately restore screen power from standby on any bike activity or wake trigger: non-zero crank cadence (`rpm > 0`), rotary encoder movement, BLE client connect or disconnect, BLE target resistance commands, active Echelon workout streaming, Echelon `0x71` LED commands, serial manual overrides, or active Wi-Fi OTA sessions.

#### Scenario: Waking the screen immediately on pedaling or encoder input
- **WHEN** the screen power controller is in standby (output off) and either crank cadence becomes `> 0` RPM or the rotary encoder moves
- **THEN** the controller immediately exits standby, drives the switch control pin to its on level, and resets its inactivity timer

#### Scenario: Keeping the screen powered during active BLE streaming or Wi-Fi OTA
- **WHEN** cadence is `0` RPM for longer than `600000 ms` while either Echelon workout streaming is enabled or a Wi-Fi OTA session is active
- **THEN** the screen power controller remains awake and keeps the `12 V` output powered on

#### Scenario: Waking the screen on BLE connection changes or resistance commands
- **WHEN** the screen power controller is in standby and a BLE client connects, disconnects, or writes a target resistance command
- **THEN** the controller immediately restores screen power and resets its inactivity timer

### Requirement: Wraparound-safe 32-bit millisecond timing
The screen power controller SHALL evaluate inactivity elapsed time using unsigned 32-bit subtraction (`nowMs - lastActivityMs`) so `millis()` rollover does not prematurely power off the screen or freeze standby detection.

#### Scenario: Preserving awake state across 32-bit clock rollover
- **WHEN** the last activity occurred at `0xFFFFF000 ms` and the controller evaluates standby at `0x00001000 ms` (`8192 ms` elapsed) with a `600000 ms` timeout
- **THEN** the controller remains awake and keeps the screen output powered on

### Requirement: Injectable hardware writers for host testing
The screen power controller SHALL allow callers to supply custom pin-mode and digital-write callbacks so pin initialization, polarity inversion, standby timeout transitions, wake triggers, rollover safety, and redundant-write suppression can be verified on native host tests without physical hardware.

#### Scenario: Verifying screen power transitions through injected callbacks
- **WHEN** custom `pinMode` and `digitalWrite` callbacks are installed and the controller initializes, idles past the timeout, and receives a wake trigger
- **THEN** all pin setup and logic-level transitions are routed through the injected callbacks
