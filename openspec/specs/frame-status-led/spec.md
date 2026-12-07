# frame-status-led Specification

## Purpose

Drives the exercise bike frame's single-color status LED via PWM to indicate Wi-Fi OTA lifecycle states, Bluetooth connection status, stand-by inactivity, and Echelon BLE `0x71` LED overrides with hardware-safe brightness limiting and host-testable pattern generation.

## Requirements

### Requirement: Single-color PWM output with safe brightness ceiling and polarity
The frame status LED driver SHALL control a single PWM output pin (or operate as a safe no-op when configured with pin `-1`), initialize the configured pin as an output driven to logical off (`0%` brightness), support configurable active-high or active-low polarity, and scale all logical brightness values (`0..255`) within a configurable hardware-safe maximum PWM duty ceiling.

#### Scenario: Initializing an active-high LED pin to off
- **WHEN** the LED driver is configured with a valid GPIO pin, `activeHigh = true`, 8-bit PWM resolution, and initialized
- **THEN** the pin is configured as `OUTPUT` and driven to raw PWM value `0`

#### Scenario: Inverting raw PWM output for active-low wiring
- **WHEN** the LED driver is configured with `activeHigh = false`, 8-bit PWM resolution, and displays `0%` (off) followed by `100%` of an active brightness ceiling of `200`
- **THEN** logical off writes raw PWM `255` and logical full ceiling writes raw PWM `55` (`255 - 200`)

#### Scenario: Capping brightness to the hardware-safe ceiling
- **WHEN** the LED driver is configured with a maximum PWM duty ceiling of `180` (out of `255`) and evaluates a pattern requesting `100%` logical brightness
- **THEN** the raw PWM output does not exceed `180` (or its active-low complement `75`)

#### Scenario: Operating safely when unwired
- **WHEN** the LED driver is configured with pin `-1`
- **THEN** initialization and updates succeed without issuing any pin-mode or PWM hardware writes

### Requirement: Suppress redundant hardware PWM writes
After initialization, the frame status LED driver SHALL skip calling the hardware PWM writer whenever an update evaluates to the same raw PWM duty value as the previously written output, while always writing the initial off state unconditionally during initialization.

#### Scenario: Initialization writes hardware output unconditionally
- **WHEN** the LED driver initializes from its default off state
- **THEN** the driver configures the pin mode and writes the off PWM value once

#### Scenario: Steady patterns skip redundant PWM writes
- **WHEN** the LED driver is displaying a steady solid or steady off state across consecutive ticks whose computed raw PWM value is unchanged
- **THEN** the hardware PWM writer is invoked only when the raw PWM value changes and zero times on unchanged ticks

### Requirement: Priority arbitration across OTA, pairing, Echelon override, BLE, and stand-by states
The frame status LED controller SHALL select the active display mode according to strict descending priority: Wi-Fi OTA `Error` latch, Wi-Fi OTA `Updating`, Wi-Fi OTA `Ready`, Wi-Fi OTA `ConnectingWifi`, BLE Pairing/Activity quick-blink latch, Echelon BLE `0x71` override (while an Echelon client is connected), BLE Connected, BLE Advertising, and Stand-by Idle.

#### Scenario: Wi-Fi OTA states preempt pairing burst, Echelon override, and BLE status
- **WHEN** a BLE pairing-activity burst or an Echelon `0x71` LED override is active and Wi-Fi OTA enters `ConnectingWifi`, `Ready`, `Updating`, or exits with an error
- **THEN** the frame LED displays the corresponding Wi-Fi OTA pattern instead of the pairing burst, Echelon override, or BLE status pattern

#### Scenario: Pairing quick-blink burst acknowledges a new client even while already connected
- **WHEN** Wi-Fi OTA is `Idle` (with no active error latch), a BLE client is already connected (with or without an Echelon `0x71` override), and a second BLE client connects or disconnects
- **THEN** the frame LED displays the BLE pairing quick-blink burst for its latch duration before returning to the active Echelon override or steady BLE connected pattern

#### Scenario: Echelon override preempts normal BLE connected pattern
- **WHEN** Wi-Fi OTA is `Idle` (with no active error or pairing latch), an Echelon client is connected, and a valid `0x71` LED command has been received
- **THEN** the frame LED displays the mapped `0x71` override output instead of the default BLE connected pattern

#### Scenario: Restoring firmware status patterns after Echelon disconnect
- **WHEN** an Echelon client disconnects while a `0x71` override is active and no other BLE client remains connected
- **THEN** the `0x71` override is cleared and, after any BLE pairing-activity burst expires, the frame LED displays the BLE advertising pattern (or stand-by once inactive)

### Requirement: Distinct single-color visual patterns for Wi-Fi OTA states
The frame status LED controller SHALL synthesize non-blocking, timestamp-driven single-color patterns for each Wi-Fi OTA state: a latched rapid error-burst blink on OTA failure (default `5000 ms`), a `4 Hz` rapid blink (`125 ms` on / `125 ms` off) during `Updating`, a repeating `1500 ms` double-blink heartbeat during `Ready`, and a `2 Hz` medium blink (`250 ms` on / `250 ms` off) during `ConnectingWifi`.

#### Scenario: Latching a visible blink pattern on transient OTA failure
- **WHEN** Wi-Fi OTA exits to `Idle` with a non-empty error reason (such as `wifi_timeout` or a flash error)
- **THEN** the LED controller latches the OTA `Error` burst pattern for the configured latch duration (`5000 ms` default) before reverting to normal BLE or stand-by patterns

#### Scenario: Keeping the Updating pattern animated during flash progress
- **WHEN** Wi-Fi OTA is in `Updating` and ticks advance at `t = 0 ms`, `t = 125 ms`, `t = 250 ms`, and `t = 375 ms`
- **THEN** the LED alternates cleanly between active brightness and off every `125 ms`

#### Scenario: Distinguishing Ready double-blink from ConnectingWifi medium blink
- **WHEN** Wi-Fi OTA transitions from `ConnectingWifi` to `Ready`
- **THEN** the LED switches from a `2 Hz` medium blink (`250 ms` on / `250 ms` off) to a repeating `1500 ms` double-blink heartbeat

### Requirement: Distinct single-color visual patterns for BLE status and stand-by
The frame status LED controller SHALL synthesize non-blocking, timestamp-driven single-color patterns for BLE and idle states: a transient `5 Hz` quick-blink burst (`100 ms` on / `100 ms` off, default `1200 ms` latch) on BLE pairing-related connect/disconnect transitions, steady active brightness for BLE Connected, a slow single blink (`500 ms` on / `1500 ms` off) for BLE Advertising, and a smooth `4000 ms` low-brightness breathing wave (configurable peak, including `0%` off) for Stand-by Idle.

#### Scenario: Flashing a quick-blink burst on BLE pairing transition
- **WHEN** the controller is awake with OTA idle and a BLE client connects (or disconnects to re-enter advertising)
- **THEN** the LED flashes a quick blink (`100 ms` on / `100 ms` off) for `1200 ms` before settling into steady active brightness (when connected) or slow single blink (when advertising)

#### Scenario: Distinguishing BLE advertising from BLE connected
- **WHEN** the controller is awake with OTA idle, no active pairing burst, and zero BLE clients connected, and then a BLE client connects and the pairing burst completes
- **THEN** the LED blinks slowly (`500 ms` on / `1500 ms` off) while advertising and displays steady active brightness once connected

#### Scenario: Breathing dimly during stand-by
- **WHEN** the LED controller is in Stand-by Idle across a `4000 ms` window
- **THEN** the LED smoothly ramps brightness up from `0` to the configured dim stand-by peak and back to `0` over `4000 ms` without exceeding the stand-by brightness cap

### Requirement: Inactivity stand-by detection and wake triggers
The frame status LED controller SHALL enter Stand-by Idle after a configurable inactivity timeout (default `60000 ms`) with zero cadence, no user resistance or encoder input, no active workout streaming, and no active OTA session, and SHALL immediately wake on non-zero cadence, resistance/encoder activity, BLE connection changes, `0x71` commands, or OTA activity using wraparound-safe unsigned timestamp arithmetic.

#### Scenario: Entering stand-by after inactivity timeout
- **WHEN** no cadence (`rpm == 0`), no encoder/resistance activity, no active BLE workout streaming, and no OTA activity occur for `60000 ms`
- **THEN** the LED controller transitions to Stand-by Idle

#### Scenario: Waking immediately on pedaling or encoder movement
- **WHEN** the LED controller is in Stand-by Idle and either cadence becomes `> 0` RPM, the rotary encoder changes level, or a BLE client connects
- **THEN** the LED controller immediately exits Stand-by Idle and displays the active BLE status pattern

#### Scenario: Handling 32-bit millisecond clock rollover safely
- **WHEN** last activity occurred at `0xFFFFF000 ms` and the controller evaluates inactivity at `0x00000500 ms` (only `5376 ms` elapsed)
- **THEN** the controller remains awake and does not prematurely enter Stand-by Idle

### Requirement: Mapping Echelon 0x71 LED payloads to single-color brightness
When an Echelon BLE `0x71` command payload is received, the frame status LED controller SHALL map all-zero payloads to `0%` (off), non-zero 1-byte or 2-byte payloads to active solid brightness, and non-zero 3-or-more-byte RGB payloads to proportional luminance/peak brightness clamped between a visible minimum and the configured hardware-safe maximum ceiling.

#### Scenario: Turning the frame LED off via Echelon 0x71
- **WHEN** a `0x71` payload of `{0x00}` or `{0x00, 0x00, 0x00}` is applied while connected
- **THEN** the LED override sets the frame LED output to `0%` (off)

#### Scenario: Scaling an RGB 0x71 payload onto the single-color LED
- **WHEN** a 3-byte `0x71` payload `{0x00, 0x80, 0x00}` is applied while connected
- **THEN** the LED override illuminates the single-color LED at a proportional non-zero brightness within the configured safe PWM ceiling

#### Scenario: Activating solid brightness for single-byte non-zero 0x71 commands
- **WHEN** a 1-byte `0x71` payload `{0x02}` is applied while connected
- **THEN** the LED override illuminates the frame LED solidly at active brightness

### Requirement: Injectable hardware writers for host testing
The frame status LED driver SHALL allow callers to supply custom pin-mode and analog/PWM-write callbacks so pin setup, polarity inversion, brightness capping, pattern generation, and redundant-write suppression can be verified without physical hardware.

#### Scenario: Verifying pattern outputs through injected writers
- **WHEN** custom `pinMode` and `analogWrite` callbacks are installed and the LED driver initializes and steps through status updates
- **THEN** all pin setup and PWM duty updates are routed through the injected callbacks
