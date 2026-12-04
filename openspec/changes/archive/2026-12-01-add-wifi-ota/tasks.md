# Tasks

## 1. PlatformIO Partition Layout & Compile-Time Config Scaffolding

- [x] 1.1 Update `platformio.ini` to add `extra_configs = platformio_override.ini` under `[platformio]`, set `board_build.partitions = default_8MB.csv` on `[env:esp32-c6-devkitc-1]`, and add `[env:esp32-c6-devkitc-1-ota]` (`extends = env:esp32-c6-devkitc-1`, `upload_protocol = espota`, `upload_port = exercise-bike.local`, `upload_flags = --port=3232`) while preserving `default_envs = esp32-c6-devkitc-1`; verify `pio project config` parses cleanly without a local override file.
- [x] 1.2 Add `platformio_override.ini` to `.gitignore` and create `platformio_override.ini.example` documenting `-DOTA_WIFI_SSID`, `-DOTA_WIFI_PASSWORD`, optional `-DOTA_HOSTNAME`, `-DOTA_PORT`, `-DOTA_TIMEOUT_MS`, `-DOTA_WIFI_CONNECT_TIMEOUT_MS`, and `[env:esp32-c6-devkitc-1-ota]` `upload_port` usage; verify `git status` ignores a test `platformio_override.ini` copy and tracks `platformio_override.ini.example`.

## 2. Platform-Independent OTA Protocol, Queue & Session Engine

- [x] 2.1 Create `include/wifi_ota.h` and platform-independent components in `src/wifi_ota.cpp` defining compile-time macro validation (`OTA_ENABLED`, `OTA_WIFI_SSID`, `OTA_WIFI_PASSWORD`, `OTA_HOSTNAME`, `OTA_PORT`, `OTA_TIMEOUT_MS`, `OTA_WIFI_CONNECT_TIMEOUT_MS`), Maintenance/OTA GATT UUID constants, `OtaProtocol` command parsing and status formatters, `OtaCmdQueue` fixed-size ring buffer, and the `OtaSession` state machine (`Idle`, `ConnectingWifi`, `Ready`, `Updating`, `Error`); verify clean compilation on `[env:native]` via `pio test -e native`.
- [x] 2.2 Create `test/test_wifi_ota/test_main.cpp` covering binary/text Control command parsing (`0x01`/`START`/`1`, `0x00`/`STOP`/`CANCEL`/`0`, case-insensitivity, `\r`/`\n` trimming, malformed/empty/oversized rejections), `OtaCmdQueue` overflow/FIFO behavior, and `OtaSession` transitions (`Idle -> ConnectingWifi -> Ready -> Updating`, Wi-Fi connect timeout, `OTA_TIMEOUT_MS` inactivity timeout, Cancel lockout during `Updating`, progress throttling at `0%`/every `10%`/`100%`, BLE disconnect persistence, `onEnterOta`/`onExitOta` hooks, and re-entry after error/cancel without reboot); verify all tests pass via `pio test -e native -f test_wifi_ota`.

## 3. ESP32-C6 BLE Maintenance/OTA GATT Service & ArduinoOTA Adapter

- [x] 3.1 Implement the Arduino/ESP32-C6 `WifiOta` adapter in `src/wifi_ota.cpp` (compiled when `#ifdef ARDUINO`): when `OTA_ENABLED=1`, register service `e5c4e100-45f2-11e7-9598-0800200c9a66` with Control (`e5c4e101-...`, `WRITE | WRITE_NR`) and Status (`e5c4e102-...`, `READ | NOTIFY`) on `BleServerManager` without altering advertising PDUs, synchronize `onWrite`/`onSubscribe`/`onConnect`/`onDisconnect` via `portMUX_TYPE`, drive non-blocking `WiFi` STA (`WiFi.persistent(false)`, `WiFi.setSleep(true)`) + unauthenticated `ArduinoOTA` (`ESPmDNS` enabled, `setRebootOnSuccess(true)`), and tear down cleanly (`ArduinoOTA.end()`, `WiFi.disconnect(true)`, `WiFi.mode(WIFI_OFF)`) on cancel/timeout/error; when `OTA_ENABLED=0`, compile lightweight no-ops; verify both default build (`pio run -e esp32-c6-devkitc-1`) and OTA-enabled build (`PLATFORMIO_BUILD_FLAGS` with `-DOTA_WIFI_SSID` / `-DOTA_WIFI_PASSWORD`) compile cleanly within flash/RAM limits.

## 4. Main Controller Motor Safety Lockdown & Boot Rollback Integration

- [x] 4.1 Integrate `WifiOta` into `src/main.cpp`: register `wifiOta.begin(bleServer)` during `setup()`, wire `onEnterOta` (`motor.stop()`, `autoControlEnabled = false`, `fitnessBle.onExternalResistanceOverride()`, `pendingFitnessBleLevel = false`) and `onExitOta` (re-read pot ADC, clamp to `400..1920`, resync `encoder.setLevel(adcToLevel(clampedADC))`, clear `encoder.hasChanged()`, set `targetADC = clampedADC`), gate `loop()` encoder/BLE-resistance/serial-drive/`autoControlEnabled` handling while `wifiOta.isActive()` is `true`, and defer rollback confirmation via `verifyRollbackLater()` + `esp_ota_mark_app_valid_cancel_rollback()` at the end of `setup()`; verify clean compilation for both `OTA_ENABLED=0` and `OTA_ENABLED=1` via `pio run -e esp32-c6-devkitc-1`.

## 5. End-to-End Verification

- [x] 5.1 Run the full native test suite (`pio test -e native`), default serial firmware build (`pio run -e esp32-c6-devkitc-1`), and OTA-enabled firmware build (`PLATFORMIO_BUILD_FLAGS='-DOTA_WIFI_SSID=\"test\" -DOTA_WIFI_PASSWORD=\"testpass\"' pio run -e esp32-c6-devkitc-1`), and verify compile-time error rejection for partial (`-DOTA_WIFI_SSID` without `-DOTA_WIFI_PASSWORD`), empty SSID, empty hostname, and out-of-range `OTA_PORT` flags plus flash/RAM size headroom.
- [x] 5.2 Flash the initial `default_8MB.csv` OTA-enabled firmware over USB serial (`pio run -e esp32-c6-devkitc-1 -t upload`), then verify on ESP32-C6 hardware: (a) Wi-Fi stays off at boot and during normal BLE/encoder operation, (b) writing `START` (`0x01`) to `e5c4e101-45f2-11e7-9598-0800200c9a66` via nRF Connect stops the motor, locks out encoder/BLE/serial motor motion, connects Wi-Fi, and notifies `READY <ip> <hostname>.local:<port>`, (c) `pio run -e esp32-c6-devkitc-1-ota -t upload` transfers and boots the new image cleanly with rollback confirmation logged, and (d) BLE `CANCEL` (`0x00`) and `OTA_TIMEOUT_MS` cleanly turn Wi-Fi off, resync physical potentiometer position without moving the motor, and allow re-entering OTA without rebooting.

## Workflow follow-up

- Archive the change after implementation and review requirements are satisfied (`openspec archive add-wifi-ota`).
- Verify the archived specs and delta merge result.
