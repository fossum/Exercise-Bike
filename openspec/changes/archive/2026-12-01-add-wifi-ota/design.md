# Design

## Context

See `proposal.md` for motivation and scope, and `specs/wifi-ota/spec.md` and `specs/resistance-control/spec.md` for normative requirements.

Current verified hardware, framework, and codebase constraints:
- **Board & SDK (`esp32-c6-devkitc-1`)**: ESP32-C6 (`8 MB` flash, `327,680 B` max RAM) running `espressif32 @ ^8.0.0` with `framework = arduino`. Precompiled Arduino-ESP32 ESP32-C6 libraries (`sdkconfig.h`) ship with `CONFIG_BT_NIMBLE_ENABLED=1`, `CONFIG_BT_NIMBLE_MAX_CONNECTIONS=3`, `CONFIG_ESP_COEX_SW_COEXIST_ENABLE=1` (Wi-Fi/BLE software coexistence), and `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=1`.
- **Flash partition capacity**: The current BLE-only `firmware.bin` is `971,888 B`. PlatformIO's default `default.csv` partition table provides `0x140000` (`1,310,720 B` / `1.25 MiB`) per OTA slot (`app0`/`app1`), leaving insufficient headroom once Wi-Fi, LWIP, mDNS, and `ArduinoOTA` are linked. The framework already ships `default_8MB.csv` with dual `0x330000` (`3,342,336 B` / `~3.19 MiB`) OTA app slots (`app0`/`app1`).
- **BLE server & advertising**: `BleServerManager` (`include/ble_server_manager.h`) supports `kMaxListeners = 4` (2 currently used by `EchelonBLE` and `FitnessBLE`, leaving 2 slots free). Its primary advertising PDU (`29/31 B`) and scan-response PDU (`24/31 B`) are explicitly hand-packed near the 31-byte legacy PDU limit.
- **Control loop (`src/main.cpp`)**: Runs a `10 ms` loop that samples `Potentiometer`, enforces hard end-stops (`400..1920` raw ADC) first, services `bleServer.update()`, `bikeBle.update()`, and `fitnessBle.update()`, processes `RotaryEncoder` and Serial `'f'`/`'r'`/`'s'` overrides, and drives `Motor` at `80%` PWM.
- **Testing architecture**: Platform-independent protocol/session modules (`EchelonSession`, `FitnessSession`) are unit-tested natively under `[env:native]` (`-std=c++17`) without Arduino headers.

## Goals / Non-Goals

**Goals:**
- Keep the Wi-Fi radio completely off (`WIFI_OFF`) at boot and during normal workouts, activating Wi-Fi + `ArduinoOTA` only when explicitly triggered over BLE.
- Support compile-time Wi-Fi and OTA configuration via `-D` flags (both via `PLATFORMIO_BUILD_FLAGS` and a gitignored `platformio_override.ini`), while compiling cleanly with `OTA_ENABLED=0` when credentials are omitted.
- Prevent any motor motion during OTA initialization, waiting, or synchronous flash writes, and safely resynchronize position if OTA mode exits without rebooting.
- Keep all command parsing, queue behavior, status formatting, and OTA lifecycle state transitions unit-tested on `[env:native]`.

**Non-Goals:**
- OTA password authentication (`ArduinoOTA.setPassword` is intentionally omitted; local-LAN exposure is bounded by BLE activation and `OTA_TIMEOUT_MS`).
- Web upload portal (`WebServer`/`HTTPUpdateServer`) or pull-based HTTP/HTTPS OTA (`HTTPUpdate`).
- Runtime Wi-Fi credential provisioning over BLE/Serial/NVS (credentials are compile-time only).
- Advertising the Maintenance/OTA service UUID in legacy BLE advertising or scan-response PDUs.

## Decisions

### 1. Compile-Time Macro Contract & PlatformIO Configuration
- **Decision**: Define compile-time configuration in `include/wifi_ota.h`:
  - Required together when enabling OTA: `OTA_WIFI_SSID` and `OTA_WIFI_PASSWORD` (string literals).
    - Neither defined → `OTA_ENABLED` defaults to `0` (unless explicitly forced `OTA_ENABLED=1`, which fails with `#error` because credentials are missing).
    - Exactly one defined → `#error` ("Both OTA_WIFI_SSID and OTA_WIFI_PASSWORD must be defined together (use empty string \"\" for open networks).").
    - Empty `OTA_WIFI_SSID` (`""`) when enabled → compile-time check failure (`static_assert` / `#error`). Empty `OTA_WIFI_PASSWORD` (`""`) is valid for open networks.
  - Optional compile-time overrides (with defaults):
    - `OTA_HOSTNAME` → `"exercise-bike"` (must be non-empty)
    - `OTA_PORT` → `3232` (`1..65535` checked via `static_assert`)
    - `OTA_TIMEOUT_MS` → `300000` (5-minute Ready inactivity timeout; `> 0`)
    - `OTA_WIFI_CONNECT_TIMEOUT_MS` → `30000` (30-second STA connect timeout; `> 0`)
- **PlatformIO integration (`platformio.ini`)**:
  - Set `board_build.partitions = default_8MB.csv` under `[env:esp32-c6-devkitc-1]`.
  - Add `extra_configs = platformio_override.ini` under `[platformio]` (verified in PlatformIO `config.py`: missing `extra_configs` glob patterns are silently skipped, so clean checkouts and CI work without creating the override file).
  - Gitignore `platformio_override.ini` in `.gitignore` and commit `platformio_override.ini.example` showing how to configure `[env:esp32-c6-devkitc-1]` `build_flags` (using `-DOTA_WIFI_SSID=\"...\"` / `-DOTA_WIFI_PASSWORD=\"...\"`) and `[env:esp32-c6-devkitc-1-ota]` (`upload_port = exercise-bike.local`).
  - Add `[env:esp32-c6-devkitc-1-ota]` extending `[env:esp32-c6-devkitc-1]` with `upload_protocol = espota`, `upload_port = exercise-bike.local`, and `upload_flags = --port=3232` (overridable in `platformio_override.ini`), while keeping `default_envs = esp32-c6-devkitc-1`.
- **Rationale**: Compile-time flags require zero NVS setup, keep secrets out of git, allow CI/default serial builds with zero flags, and let users configure either via `platformio_override.ini` or CLI `PLATFORMIO_BUILD_FLAGS`.
- **Alternative considered**: Storing credentials in NVS via BLE or Serial provisioning. Rejected because the requirement explicitly specifies compile-time configuration.

### 2. Custom BLE Maintenance/OTA GATT Service on `BleServerManager`
- **Decision**: When `OTA_ENABLED == 1`, `WifiOta::begin(BleServerManager&)` registers a custom 128-bit GATT service derived from the project's existing base UUID family (`e5c4e1xx-45f2-11e7-9598-0800200c9a66`) on the shared `BLEServer*`:
  - Service: `e5c4e100-45f2-11e7-9598-0800200c9a66`
  - Control characteristic (`e5c4e101-45f2-11e7-9598-0800200c9a66`): `WRITE | WRITE_NR`
  - Status characteristic (`e5c4e102-45f2-11e7-9598-0800200c9a66`): `READ | NOTIFY`
  - Registers a `BleConnectionListener` on `BleServerManager` (occupying slot 3 of `kMaxListeners = 4`) to track active BLE clients and Status CCCD subscription count without altering `BleAdvBuilder::buildPrimaryAdvPayload` (`29 B`) or `buildScanResponsePayload` (`24 B`).
- **Command & Status formats**:
  - Control accepts binary (`{0x01}` = Start, `{0x00}` = Cancel) and case-insensitive UTF-8 text (`"START"`, `"1"` = Start; `"STOP"`, `"CANCEL"`, `"0"` = Cancel) after trimming trailing `\r`/`\n` whitespace, so generic BLE tools like nRF Connect work trivially in either UTF-8 or ByteArray mode.
  - Status holds UTF-8 strings (`IDLE`, `CONNECTING`, `READY <ip> <hostname>.local:<port>`, `UPDATING <pct>%`, `ERROR <reason>`, `IDLE (err: <reason>)`), updating the characteristic value before notifying subscribed clients.
- **Disconnect persistence**: Disconnecting the triggering BLE client does **not** cancel active OTA mode, because users frequently switch from a phone BLE app to their laptop for `pio run -t upload` (or BLE may drop briefly while Wi-Fi associates).
- **Rationale**: Putting the trigger on the existing `BLEServer` avoids adding a physical button or opening the bike serial port while keeping `BleServerManager` advertising PDUs untouched (GATT discovery exposes the service to any connected BLE client such as nRF Connect).
- **Alternative considered**: Advertising the OTA service UUID in `BleAdvBuilder`. Rejected because primary PDU is `29/31 B` and scan response is `24/31 B` with no room for a 128-bit UUID.

### 3. Platform-Independent `OtaProtocol` / `OtaCmdQueue` / `OtaSession` Architecture
- **Decision**: Follow the same split used by `EchelonBLE` and `FitnessBLE`:
  - `OtaProtocol`: pure C++ command parser (`parseCommand`) and status string formatters.
  - `OtaCmdQueue`: fixed-size ring buffer (`capacity = 8`, `maxLen = 16 B`) synchronized via `portMUX_TYPE` spinlock in NimBLE `onWrite`, drained exclusively in `loopTask`.
  - `OtaSession`: pure C++ state machine (`State::Idle`, `State::ConnectingWifi`, `State::Ready`, `State::Updating`, `State::Error`) accepting `Config` (`timeoutMs`, `wifiConnectTimeoutMs`, `hostname`, `port`) and `Transport` callbacks (`startWifi`, `stopWifi`, `isWifiConnected`, `getLocalIp`, `startOta`, `handleOta`, `stopOta`, `notifyStatus`, `onEnterOta`, `onExitOta`, `logLine`).
  - `WifiOta`: thin ESP32 Arduino/NimBLE wrapper (`#ifdef ARDUINO` + `#if OTA_ENABLED`). When `OTA_ENABLED == 0`, `WifiOta` compiles to empty inline/no-op methods returning `isActive() == false` so `src/main.cpp` needs minimal `#if` branching.
- **Rationale**: Isolates Arduino `WiFi`, `ESPmDNS`, `ArduinoOTA`, and `BLECharacteristic` dependencies behind clean interfaces so state transitions, timeouts, progress throttling, disconnect resilience, and command parsing are 100% testable under `[env:native]`.

### 4. ESP32-C6 Wi-Fi/BLE Coexistence & Clean Restartability
- **Decision**:
  - At boot, Wi-Fi stays off (`WIFI_OFF`; `WiFi.mode` is never touched until `Start` is processed).
  - On entering `ConnectingWifi`: call `WiFi.persistent(false)`, `WiFi.mode(WIFI_STA)`, `WiFi.setSleep(true)` (required by ESP-IDF software coexistence when BLE is simultaneously active on the single 2.4 GHz radio), `WiFi.setHostname(hostname)`, and `WiFi.begin(ssid, password)` (non-blocking; `OtaSession::update()` polls `WiFi.status() == WL_CONNECTED` without `delay()` loops).
  - On `WL_CONNECTED`: configure `ArduinoOTA` (`setHostname`, `setPort`, `setMdnsEnabled(true)`, `setRebootOnSuccess(true)` — note `ArduinoOTA.cpp` ignores `setHostname`/`setPort` once `_hostname`/`_port` are set, which is safe because compile-time values are constant across sessions; callbacks `onStart`, `onProgress`, `onEnd`, `onError` are registered once before first `begin()`), then call `ArduinoOTA.begin()`.
  - On `Cancel`, `Ready` inactivity timeout (`OTA_TIMEOUT_MS`), Wi-Fi connect timeout (`OTA_WIFI_CONNECT_TIMEOUT_MS`), or `onError`: call `ArduinoOTA.end()` (verified in `ArduinoOTA.cpp`: sets `_initialized = false`, stops `_udp_ota`, calls `MDNS.end()`, resets `_state = OTA_IDLE`), then `WiFi.disconnect(true)` and `WiFi.mode(WIFI_OFF)`.
  - On `onStart`: transition `OtaSession` to `Updating`, ignore `Cancel` commands while writing flash, throttle progress status notifications (`0%`, every `10%`, `100%`), and let `ArduinoOTA` reboot on success (`setRebootOnSuccess(true)`).
- **Rationale**: Non-blocking Wi-Fi polling keeps the `10 ms` loop responsive for BLE Status updates and Cancel commands; full `ArduinoOTA.end()` + `WiFi.mode(WIFI_OFF)` ensures zero radio contention after exit and repeatable sessions without rebooting.
- **Alternative considered**: Calling `BLEDevice::deinit()` during OTA. Rejected as unnecessary on ESP32-C6 with `CONFIG_ESP_COEX_SW_COEXIST_ENABLE=1`, and keeping BLE active lets the user monitor `UPDATING <pct>%` or cancel during `ConnectingWifi`/`Ready`. (Note: during `_runUpdate()` inside `ArduinoOTA.handle()`, the TCP upload blocks `loopTask` synchronously; progress notifications sent from `onProgress` callbacks inside `_runUpdate()` still go through NimBLE's FreeRTOS host task.)

### 5. Motor Safety Lockdown & Position Resync in `src/main.cpp`
- **Decision**: Wire `WifiOta` callbacks and loop gating in `src/main.cpp`:
  - `loop()` order:
    1. Read `Potentiometer` and enforce hard end-stop safety cutoff (`400..1920`).
    2. `bleServer.update()`.
    3. `wifiOta.update()` (before BLE telemetry/resistance updates and motor control so entering/exiting OTA takes effect immediately on the same tick).
    4. `bikeBle.update(...)` and `fitnessBle.update(...)` continue streaming passive telemetry if connected, EXCEPT when `wifiOta.isActive()` is `true`:
       - On enter (`onEnterOta`): `motor.stop()`, `autoControlEnabled = false`, `fitnessBle.onExternalResistanceOverride()`, `pendingFitnessBleLevel = false`.
       - While `wifiOta.isActive()`: enforce `motor.stop()`, drain/clear `encoder.hasChanged()` without moving `targetADC`, ignore BLE `onTargetResistanceChanged` updates (guard inside callbacks or skip applying while `wifiOta.isActive()`), ignore serial `'f'`/`'r'` drive commands, and skip closed-loop PID/deadband motor control.
       - On exit (`onExitOta` when returning to `Idle` without reboot): re-read `pot.read().getRaw()`, clamp to `[MIN_SAFE_ADC, MAX_SAFE_ADC]`, sync `encoder.setLevel(adcToLevel(clampedADC))`, clear `encoder.hasChanged()`, set `targetADC = clampedADC`, and leave `autoControlEnabled = false` (or `true` with `targetADC == clampedADC` inside deadband `0 <= 25`, keeping motor stationary — specifically setting `targetADC = clampedADC` and clearing `encoder.hasChanged()` guarantees zero motor movement until a new user/BLE input).
- **Rationale**: `ArduinoOTA.handle()` runs `_runUpdate()` synchronously inside `loopTask`. Stopping the motor and disabling the H-bridge (`PIN_STBY = LOW`) *before* `ArduinoOTA` can ever receive an invite guarantees the motor can never remain energized during a blocking flash write.

### 6. Dual-Slot `default_8MB.csv` Partition Layout & Deferred Rollback Verification
- **Decision**:
  - Set `board_build.partitions = default_8MB.csv` on `esp32-c6-devkitc-1` (`app0` = `0x330000`, `app1` = `0x330000`, `otadata` = `0x2000`, `coredump` = `0x10000`).
  - Because `sdkconfig.h` has `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=1`, Arduino-ESP32 normally marks the OTA partition valid early inside `initArduino()` *before* `setup()` runs. Override the weak hook `extern "C" bool verifyRollbackLater() { return true; }` (compiled on ESP32 builds) and call `esp_ota_mark_app_valid_cancel_rollback()` at the end of `setup()` after `pot`, `motor`, `encoder`, `cadence`, `bleServer`, `bikeBle`, `fitnessBle`, and `wifiOta` have initialized cleanly.
- **Rationale**: Early `initArduino()` validation would confirm a broken image that crashes during BLE or peripheral initialization; deferring confirmation to the end of `setup()` ensures genuine boot-time protection using the bootloader's built-in rollback mechanism.

## Risks / Trade-offs

- **[Risk] Partition table migration requires initial USB serial flash** → Mitigation: Document clearly in `tasks.md` and user instructions that `default_8MB.csv` changes flash offsets (`app1` moves from `0x150000` to `0x340000`), so the first build with this layout must be flashed over USB serial (`pio run -t upload`).
- **[Risk] Concurrent NimBLE + Wi-Fi + LWIP + mDNS RAM usage on 320 KB ESP32-C6 SRAM** → Mitigation: Wi-Fi is only initialized on demand when OTA is triggered; `WiFi.persistent(false)` avoids extra flash/NVS writes; verify build-time static RAM usage (`.bss`/`.data`) and test runtime BLE+Wi-Fi OTA activation on hardware before archiving.
- **[Risk] Unauthenticated local-LAN `ArduinoOTA` port (`3232`)** → Mitigation: Wi-Fi and port `3232` are closed at all times except during the BLE-triggered OTA window (`OTA_TIMEOUT_MS` default `5 minutes`), and the motor is locked stopped throughout OTA mode.
- **[Risk] Synchronous flash write blocks `loopTask` during `UPDATING`** → Mitigation: Motor is guaranteed stopped (`PIN_STBY = LOW`) before `ArduinoOTA.handle()` executes `_runUpdate()`, and watchdog/reboot behavior is handled by `Update` + `ArduinoOTA`'s `ESP.restart()` on completion.

## Migration Plan

1. Flash the firmware built with `board_build.partitions = default_8MB.csv` and compile-time `OTA_WIFI_SSID` / `OTA_WIFI_PASSWORD` **once over USB serial** (`pio run -e esp32-c6-devkitc-1 -t upload`) so the bootloader and `default_8MB.csv` partition table are written to flash.
2. For subsequent wireless updates:
   - Connect via BLE (e.g., nRF Connect) to `ECHEX-5s-109843`, open service `e5c4e100-45f2-11e7-9598-0800200c9a66`, subscribe to Status (`e5c4e102-...`), and write `START` (or `0x01`) to Control (`e5c4e101-...`).
   - Wait for `READY <ip> exercise-bike.local:3232`.
   - Run `pio run -e esp32-c6-devkitc-1-ota -t upload`.
   - Device reboots into the new slot and confirms `esp_ota_mark_app_valid_cancel_rollback()` at the end of `setup()`.
3. Rollback: If a flashed image crashes before reaching the end of `setup()`, the bootloader automatically rolls back to the previous OTA partition on reset; USB serial flashing also remains available as fallback.
