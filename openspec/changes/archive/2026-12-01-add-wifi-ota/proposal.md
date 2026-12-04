# Proposal

## Why

The ESP32-C6 controller is mounted inside the exercise bike housing, making wired USB firmware updates inconvenient once assembled. Adding on-demand Wi-Fi OTA firmware updates (`ArduinoOTA` / `espota`) triggered via a BLE command eliminates physical disassembly for firmware updates while keeping Wi-Fi completely off during normal workouts (avoiding 2.4 GHz BLE coexistence overhead), and compile-time `-D` build arguments keep Wi-Fi credentials out of version control while allowing default serial builds to compile without secrets.

## What Changes

- Add compile-time OTA configuration flags (`OTA_WIFI_SSID`, `OTA_WIFI_PASSWORD`, plus optional `OTA_HOSTNAME` defaulting to `"exercise-bike"`, `OTA_PORT` defaulting to `3232`, `OTA_TIMEOUT_MS` defaulting to `300000`, and `OTA_WIFI_CONNECT_TIMEOUT_MS` defaulting to `30000`):
  - When `OTA_WIFI_SSID` and `OTA_WIFI_PASSWORD` are both omitted, the firmware compiles cleanly with OTA disabled (`OTA_ENABLED=0`) so default serial builds and CI require no Wi-Fi secrets.
  - When partial or invalid configuration is supplied (e.g., only one of `OTA_WIFI_SSID`/`OTA_WIFI_PASSWORD`, empty `OTA_WIFI_SSID` or `OTA_HOSTNAME`, or invalid `OTA_PORT`), fail compilation with `#error` / `static_assert`.
  - Unauthenticated local-LAN `ArduinoOTA` updates (no OTA password authentication), mitigated by on-demand BLE activation and an automatic inactivity timeout.
- Add an on-demand BLE Maintenance/OTA GATT Service (`e5c4e100-45f2-11e7-9598-0800200c9a66`) on the shared `BleServerManager` (active when `OTA_ENABLED=1`) without altering the existing 29-byte primary advertising PDU or 24-byte scan-response PDU:
  - Control characteristic (`e5c4e101-45f2-11e7-9598-0800200c9a66`, Write / Write Without Response) to enter (`0x01` / `"START"` / `"1"`) or cancel (`0x00` / `"STOP"` / `"CANCEL"` / `"0"`) OTA mode.
  - Status characteristic (`e5c4e102-45f2-11e7-9598-0800200c9a66`, Read / Notify) reporting UTF-8 OTA lifecycle states (`IDLE`, `CONNECTING`, `READY <ip> <hostname>.local:<port>`, `UPDATING <pct>%`, `ERROR <reason>`, and `IDLE (err: <reason>)`).
- Implement the `WifiOta` subsystem (`OtaProtocol`, `OtaCmdQueue`, `OtaSession`, and ESP32 Arduino adapter):
  - Keeps Wi-Fi off (`WIFI_OFF`) at boot and during normal workouts; connects to Wi-Fi STA on demand (`WiFi.persistent(false)`, `WiFi.setSleep(true)` for ESP32-C6 BLE/Wi-Fi coexistence), starts `ArduinoOTA` over mDNS (`<hostname>.local:<port>`), stays active across BLE client disconnects, and tears down `ArduinoOTA.end()`, `WiFi.disconnect(true)`, and `WiFi.mode(WIFI_OFF)` cleanly on cancel, Wi-Fi timeout, inactivity timeout, or error so OTA mode can be re-entered without rebooting.
- Enforce motor safety lockdown during OTA mode in `src/main.cpp`:
  - Immediately stop the motor (`motor.stop()`), disable automatic resistance control, cancel active FTMS ERG/Simulation mode, and ignore encoder, BLE resistance, and serial `'f'`/`'r'` motor drive commands while OTA mode is active.
  - Upon exiting OTA mode without a reboot (cancel, timeout, or error), resynchronize `encoder` level and `targetADC` to the clamped physical potentiometer ADC before resuming normal control.
- Update PlatformIO build and partition configuration:
  - Switch `esp32-c6-devkitc-1` to `board_build.partitions = default_8MB.csv` (dual `0x330000` / ~3.19 MB OTA app slots instead of 1.25 MB `default.csv` slots that would overflow once Wi-Fi + mDNS + ArduinoOTA are linked).
  - Load gitignored `platformio_override.ini` via `extra_configs` in `platformio.ini`, commit `platformio_override.ini.example`, and add an optional `[env:esp32-c6-devkitc-1-ota]` (`upload_protocol = espota`) environment while preserving `default_envs = esp32-c6-devkitc-1`.
  - Defer ESP32-C6 OTA bootloader rollback confirmation (`verifyRollbackLater()` + `esp_ota_mark_app_valid_cancel_rollback()` at the end of `setup()`).

## Capabilities

### New Capabilities
- `wifi-ota`: Compile-time configured, BLE-triggered on-demand Wi-Fi STA and `ArduinoOTA` (`espota`/mDNS) firmware update lifecycle, BLE Maintenance/OTA GATT service, 8 MB dual-slot OTA partition layout, and deferred boot rollback verification.

### Modified Capabilities
- `resistance-control`: Lock down motor movement and ignore resistance/drive commands while OTA mode is active, and resynchronize encoder level and `targetADC` to the clamped physical potentiometer position upon exiting OTA mode.

## Impact

- **Firmware / Code**:
  - New files: `include/wifi_ota.h`, `src/wifi_ota.cpp`, `test/test_wifi_ota/test_main.cpp`, `platformio_override.ini.example`.
  - Modified files: `platformio.ini`, `.gitignore`, `src/main.cpp`.
- **Dependencies**: Uses built-in ESP32 Arduino libraries (`WiFi`, `ESPmDNS`, `ArduinoOTA`, `Update`, `esp_ota_ops.h`) already installed with `espressif32 @ ^8.0.0`; no new external PlatformIO libraries required.
- **Deployment / Migration**: Switching `esp32-c6-devkitc-1` from `default.csv` to `default_8MB.csv` requires one initial USB serial flash to write the new partition table before wireless `espota` updates can be used.
- **Testing**: Pure C++ command parsing, queue behavior, status formatting, and OTA lifecycle state machine are unit-tested on `[env:native]` via Unity tests, alongside default (`OTA_ENABLED=0`) and OTA-enabled (`OTA_ENABLED=1`) ESP32-C6 firmware builds.
