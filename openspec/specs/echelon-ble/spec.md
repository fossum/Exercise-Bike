# echelon-ble Specification

## Purpose

Emulates an Echelon exercise bike BLE GATT peripheral (`0x69f0` discovery service and `0x69f1` communication service) so compatible fitness apps can read device metadata, control workout state, command resistance levels (`1..32`), and receive real-time cadence, elapsed workout duration, crank revolutions, and resistance telemetry.

## Requirements

### Requirement: Frame integrity validation and non-blocking write queueing
The Echelon BLE subsystem SHALL enqueue GATT writes without blocking ATT acknowledgments, reject empty or oversized (`> 64 B`) payloads without truncating, coalesce pending `0xB1` resistance-setpoint frames in the queue so rapid slider bursts preserve the latest target level, and reject any RX frame whose header (`0xF0`), payload-length byte (`len == rx[2] + 4`), or 8-bit modular checksum is invalid.

#### Scenario: Rejecting corrupted or length-mismatched resistance commands
- **WHEN** a `0xB1` packet arrives with a corrupted checksum or with `len != rx[2] + 4`
- **THEN** the frame is logged as rejected and ignored without invoking the target-resistance callback or sending `0xD2`

#### Scenario: Coalescing rapid tablet resistance slider drags
- **WHEN** multiple valid `0xB1` frames are queued before `update()` runs
- **THEN** the queue updates the pending `0xB1` slot in place so the final target level is applied without overflowing the queue

### Requirement: Workout control state machine with pause and resume preservation
The Echelon BLE subsystem SHALL handle `0xB0` control commands for `Stop (0x00)`, `Start (0x01)`, and `Pause (0x02)` (ignoring invalid state bytes `> 0x02`), emit `0xD0` state acknowledgments, stream `0xD1` workout status and `0xD2` resistance notifications every `1000 ms` without cumulative loop-period drift while in `Start (0x01)`, preserve accumulated elapsed duration and crank revolutions across `Pause (0x02) -> Start (0x01)` resume cycles, and reset accumulators only on `Stop (0x00)` or a new `Stop -> Start` transition.

#### Scenario: Pausing and resuming an active workout
- **WHEN** a workout runs for `45 s` and `60` revolutions, transitions to `Pause (0x02)` for `30 s`, and resumes with `Start (0x01)`
- **THEN** streaming pauses during `0x02` and resumes from `45 s` and `60` revolutions on `0x01` without zeroing prior progress

### Requirement: Thread-safe connection lifecycle and subscription-gated notifications
The Echelon BLE subsystem SHALL attach its `0x69f0` and `0x69f1` GATT services to the shared BLE server and advertising coordinator (rather than exclusively owning `BLEDevice`, `BLEServer`, or `BLEAdvertising` callbacks), synchronize NimBLE host callbacks (`onConnect`, `onDisconnect`, `onSubscribe`, `onRead`, `onWrite`) with `loopTask` via spinlocks, flush queued RX frames and reset session state across Echelon client disconnects, avoid `Serial` blocking inside BLE host callbacks, and gate `0x69f4` notifications on active client subscription without prematurely latching `_lastSentResistance` while unsubscribed.

#### Scenario: Resistance command arriving before notification subscription completes
- **WHEN** a valid `0xB1` command updates target resistance before the client subscribes to `0x69f4`
- **THEN** the target callback fires immediately and the `0xD2` resistance notification is deferred and transmitted once `0x69f4` subscription becomes active

#### Scenario: Coexisting with Fitness BLE clients on the shared server
- **WHEN** an exercise watch connects to CPS/CSC on the shared BLE server while an Echelon client is not subscribed (or connects concurrently)
- **THEN** the Echelon service remains registered and discoverable without crashing or corrupting Echelon session state when the non-Echelon client disconnects

### Requirement: Echelon 0x71 LED command dispatch and disconnect reset
The Echelon BLE subsystem SHALL validate `0x71` (`SET_LED_COLOR`) frames using standard frame header, length, and checksum validation, invoke an optional application LED command callback with the raw payload bytes whenever a valid `0x71` frame has a non-empty payload (`payloadLen >= 1`), ignore zero-length `0x71` payloads without sending a response frame, and invoke an optional LED reset callback (or clear active override state) when the Echelon session resets on client disconnect.

#### Scenario: Dispatching a valid 0x71 LED command payload
- **WHEN** a valid `0x71` frame such as `F0 71 03 00 FF 00 63` (header `0xF0`, cmd `0x71`, payload length `3`, payload `{0x00, 0xFF, 0x00}`, valid checksum) is processed
- **THEN** the Echelon BLE subsystem invokes the registered LED command callback with `{0x00, 0xFF, 0x00}` and length `3`, and sends no response frame on `0x69f3`

#### Scenario: Rejecting malformed or empty-payload 0x71 frames
- **WHEN** a `0x71` frame arrives with an invalid checksum, mismatched length, or zero-length payload (`rx[2] == 0`)
- **THEN** the LED command callback is not invoked

#### Scenario: Clearing LED override on Echelon client disconnect
- **WHEN** a connected Echelon client that previously sent a `0x71` LED command disconnects
- **THEN** the Echelon session resets and notifies the application to clear the active Echelon LED override
