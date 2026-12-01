# Spec Delta

## MODIFIED Requirements

### Requirement: Thread-safe connection lifecycle and subscription-gated notifications
The Echelon BLE subsystem SHALL attach its `0x69f0` and `0x69f1` GATT services to the shared BLE server and advertising coordinator (rather than exclusively owning `BLEDevice`, `BLEServer`, or `BLEAdvertising` callbacks), synchronize NimBLE host callbacks (`onConnect`, `onDisconnect`, `onSubscribe`, `onRead`, `onWrite`) with `loopTask` via spinlocks, flush queued RX frames and reset session state across Echelon client disconnects, avoid `Serial` blocking inside BLE host callbacks, and gate `0x69f4` notifications on active client subscription without prematurely latching `_lastSentResistance` while unsubscribed.

#### Scenario: Resistance command arriving before notification subscription completes
- **WHEN** a valid `0xB1` command updates target resistance before the client subscribes to `0x69f4`
- **THEN** the target callback fires immediately and the `0xD2` resistance notification is deferred and transmitted once `0x69f4` subscription becomes active

#### Scenario: Coexisting with Fitness BLE clients on the shared server
- **WHEN** an exercise watch connects to CPS/CSC on the shared BLE server while an Echelon client is not subscribed (or connects concurrently)
- **THEN** the Echelon service remains registered and discoverable without crashing or corrupting Echelon session state when the non-Echelon client disconnects
