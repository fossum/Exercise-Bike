# Spec Delta

## ADDED Requirements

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
