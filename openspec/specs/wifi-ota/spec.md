# wifi-ota Specification

## Purpose

Provides compile-time configured, BLE-triggered on-demand Wi-Fi OTA firmware updates (`espota` over mDNS) on the ESP32-C6 without Wi-Fi radio overhead during normal workouts or credentials stored in version control.

## Requirements

### Requirement: Compile-time OTA credential configuration and defaults
The firmware SHALL accept Wi-Fi OTA configuration through compile-time build flags (`OTA_WIFI_SSID`, `OTA_WIFI_PASSWORD`, `OTA_HOSTNAME`, `OTA_PORT`, `OTA_TIMEOUT_MS`, and `OTA_WIFI_CONNECT_TIMEOUT_MS`), disable OTA cleanly when Wi-Fi credentials are omitted, reject invalid or partial definitions at compile time, and operate without OTA password authentication.

#### Scenario: Building without Wi-Fi credentials disables OTA cleanly
- **WHEN** neither `OTA_WIFI_SSID` nor `OTA_WIFI_PASSWORD` is defined at compile time
- **THEN** the firmware compiles cleanly with OTA disabled (`OTA_ENABLED=0`), no Wi-Fi or OTA stack is initialized, and no BLE OTA service is exposed

#### Scenario: Building with valid credentials uses defaults and unauthenticated OTA
- **WHEN** `OTA_WIFI_SSID` and `OTA_WIFI_PASSWORD` are both defined (including an empty `OTA_WIFI_PASSWORD` `""` for open networks) and optional flags are omitted
- **THEN** the firmware enables OTA (`OTA_ENABLED=1`) with default `OTA_HOSTNAME="exercise-bike"`, `OTA_PORT=3232`, `OTA_TIMEOUT_MS=300000`, and `OTA_WIFI_CONNECT_TIMEOUT_MS=30000`, and accepts local-LAN `espota` uploads without an OTA password

#### Scenario: Rejecting partial or invalid compile-time OTA configuration
- **WHEN** only one of `OTA_WIFI_SSID` or `OTA_WIFI_PASSWORD` is defined, `OTA_WIFI_SSID` or `OTA_HOSTNAME` is empty, or `OTA_PORT` is `0` or greater than `65535`
- **THEN** compilation fails with a diagnostic compile-time error

### Requirement: BLE Maintenance/OTA GATT service registration and advertising preservation
When OTA is enabled at compile time, the firmware SHALL register the custom BLE Maintenance/OTA GATT service (`e5c4e100-45f2-11e7-9598-0800200c9a66`) with Control (`e5c4e101-45f2-11e7-9598-0800200c9a66`, Write and Write Without Response) and Status (`e5c4e102-45f2-11e7-9598-0800200c9a66`, Read and Notify) characteristics on the shared BLE server without altering existing BLE advertising payloads.

#### Scenario: Registering the OTA service without overflowing advertising PDUs
- **WHEN** the firmware initializes BLE with `OTA_ENABLED=1`
- **THEN** the Maintenance/OTA service and its Control and Status characteristics are discoverable via GATT service discovery, while the primary (`29 B`) and scan-response (`24 B`) advertising PDUs remain unchanged

#### Scenario: Omitting the OTA service when OTA is disabled
- **WHEN** the firmware initializes BLE with `OTA_ENABLED=0`
- **THEN** the Maintenance/OTA GATT service (`e5c4e100-45f2-11e7-9598-0800200c9a66`) is not registered on the BLE server

### Requirement: BLE Maintenance/OTA command handling and status reporting
The BLE Maintenance/OTA service SHALL accept start (`0x01`, `START`, `1`) and cancel (`0x00`, `STOP`, `CANCEL`, `0`) commands case-insensitively with optional trailing `\r` or `\n`, ignore malformed payloads without blocking BLE callbacks, persist active OTA mode across BLE client disconnects, and expose UTF-8 status strings on Read and Notify.

#### Scenario: Triggering OTA mode via binary or text command
- **WHEN** a BLE client writes `0x01` or `"start\n"` (case-insensitive) to the Control characteristic while OTA is idle
- **THEN** the command is queued without blocking the BLE callback and transitions OTA mode to `ConnectingWifi`, updating the Status characteristic and notifying subscribers with `"CONNECTING"`

#### Scenario: Cancelling OTA mode via binary or text command
- **WHEN** a BLE client writes `0x00` or `"STOP"`, `"CANCEL"`, or `"0"` (case-insensitive) while OTA is connecting or ready
- **THEN** the OTA subsystem exits OTA mode, turns Wi-Fi off, and updates Status to `"IDLE"`

#### Scenario: Ignoring malformed Control payloads
- **WHEN** a BLE client writes an empty, oversized, or unrecognized payload to the Control characteristic
- **THEN** the payload is ignored and the current OTA state and Status value remain unchanged

#### Scenario: Persisting OTA mode across BLE client disconnect
- **WHEN** the BLE client that triggered OTA mode disconnects while OTA is connecting, ready, or updating
- **THEN** OTA mode remains active until update completion, explicit cancel, timeout, or error

#### Scenario: Formatting UTF-8 status strings across lifecycle states
- **WHEN** OTA state transitions through `Idle`, `ConnectingWifi`, `Ready`, `Updating`, and `Error`
- **THEN** the Status characteristic reflects `"IDLE"`, `"CONNECTING"`, `"READY <ip> <hostname>.local:<port>"`, `"UPDATING <pct>%"`, `"ERROR <reason>"`, and `"IDLE (err: <reason>)"` respectively

### Requirement: On-demand Wi-Fi activation and espota readiness
The OTA subsystem SHALL keep Wi-Fi off at boot and during normal workouts, connect to the configured Wi-Fi STA network in non-persistent coexistence sleep mode only upon an OTA start command, and start an unauthenticated mDNS `espota` listener on `<hostname>.local:<port>` once connected.

#### Scenario: Booting with Wi-Fi radio disabled
- **WHEN** the device boots with `OTA_ENABLED=1`
- **THEN** OTA starts in `Idle` with Status `"IDLE"` and Wi-Fi remains off until a BLE OTA start command is received

#### Scenario: Entering Ready state on Wi-Fi connection
- **WHEN** Wi-Fi STA connects to `OTA_WIFI_SSID` after an OTA start command
- **THEN** the device starts mDNS (`<hostname>.local`) and the `espota` listener on `OTA_PORT`, enters `Ready`, starts the `OTA_TIMEOUT_MS` inactivity timer, and notifies `"READY <ip> <hostname>.local:<port>"`

### Requirement: OTA update execution, timeouts, cancellation, and radio teardown
The OTA subsystem SHALL enforce `OTA_WIFI_CONNECT_TIMEOUT_MS` and `OTA_TIMEOUT_MS` timeouts, ignore cancel commands while a flash write is active, emit throttled progress notifications (`0%`, every `10%`, `100%`), reboot after successful flash, and tear down the OTA listener, mDNS, and Wi-Fi radio on cancel, timeout, or error so OTA can be re-entered without rebooting.

#### Scenario: Timing out while connecting to Wi-Fi
- **WHEN** Wi-Fi STA fails to connect within `OTA_WIFI_CONNECT_TIMEOUT_MS`
- **THEN** the OTA subsystem tears down Wi-Fi to off, logs the timeout, notifies `"ERROR wifi_timeout"` followed by `"IDLE (err: wifi_timeout)"`, and allows a subsequent BLE start command without rebooting

#### Scenario: Timing out while waiting for an upload in Ready state
- **WHEN** no `espota` upload begins within `OTA_TIMEOUT_MS` after entering `Ready`
- **THEN** the OTA subsystem stops the `espota` listener and mDNS, disconnects and disables Wi-Fi, logs the inactivity timeout, and returns to `Idle` (`"IDLE"`)

#### Scenario: Receiving and applying an OTA firmware image
- **WHEN** an `espota` upload starts from `Ready`
- **THEN** OTA transitions to `Updating`, ignores any BLE cancel commands during flash writes, emits throttled progress updates (`0%`, every `10%`, `100%`) over Serial and Status Notify, and reboots into the updated slot on completion

#### Scenario: Recovering cleanly from an OTA transfer error
- **WHEN** an `espota` transfer fails with an authentication, begin, connect, receive, or end error
- **THEN** the OTA subsystem logs the error, stops the `espota` listener, mDNS, and Wi-Fi radio, notifies `"ERROR <reason>"` and `"IDLE (err: <reason>)"`, and permits another OTA attempt via BLE without rebooting

### Requirement: Dual-slot 8 MB OTA partition layout and PlatformIO configuration
The ESP32-C6 PlatformIO configuration SHALL use the `default_8MB.csv` dual-slot OTA partition table, load gitignored local build overrides alongside a committed example override file, and provide an optional `espota` upload environment while keeping USB serial as the default upload environment.

#### Scenario: Default USB serial build without local override file
- **WHEN** building the default `esp32-c6-devkitc-1` environment without a local `platformio_override.ini` or `OTA_WIFI_*` flags
- **THEN** PlatformIO builds cleanly with the `default_8MB.csv` partition layout and OTA disabled

#### Scenario: Wireless OTA upload using the optional espota environment
- **WHEN** local Wi-Fi credentials are provided via `platformio_override.ini` or `PLATFORMIO_BUILD_FLAGS` and the `espota` environment is uploaded after triggering BLE OTA mode
- **THEN** PlatformIO builds with OTA enabled and uploads the firmware wirelessly over `espota` to `<hostname>.local`

### Requirement: Deferred OTA boot verification and rollback safety
On ESP32-C6 builds with bootloader app rollback enabled, the firmware SHALL defer OTA image confirmation until startup initialization of hardware, sensors, BLE, and OTA completes, confirming the running partition valid only after startup succeeds.

#### Scenario: Confirming a newly flashed OTA image after successful startup
- **WHEN** the ESP32-C6 boots into a newly flashed `ESP_OTA_IMG_PENDING_VERIFY` partition and completes all peripheral, BLE, and OTA initialization cleanly
- **THEN** the firmware marks the running OTA image valid and cancels bootloader rollback

#### Scenario: Leaving an unconfirmed image eligible for rollback on early boot failure
- **WHEN** a newly flashed OTA image crashes or resets before completing startup initialization
- **THEN** the image remains unconfirmed so the bootloader rolls back to the previous working OTA partition on the next reset
