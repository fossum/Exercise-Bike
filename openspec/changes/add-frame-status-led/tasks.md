# Tasks

## 1. GPIO Pin Assignment & Hardware Specification Documentation

- [x] 1.1 Add `FRAME_LED_PIN` (`GPIO 10`, with a comment noting `-1` disables the driver when unwired and that an external current-limiting resistor or transistor driver is required) to `include/pins.h`; verify the default ESP32-C6 build compiles cleanly via `pio run -e esp32-c6-devkitc-1`.
- [x] 1.2 Add `FRAME_LED_PIN` (`GPIO 10`) to the ESP32-C6 GPIO Assignment Summary and add a concise Frame Status LED entry under Device Details in `docs/pinouts.md` linking to `docs/frame-led.md`; verify the pin table matches `include/pins.h`.
- [x] 1.3 Create `docs/frame-led.md` with the durable hardware specifications and usage reference—measured LED electrical characteristics (`~2.4–2.7 V`), ASCII schematics and resistor/current math for Option A (`100–220 Ω` series resistor from `3.3 V` GPIO) and Option B (low-side NPN/N-MOSFET stage), ESP32-C6 GPIO limits vs. `maxBrightness` PWM ceiling, harness/connector & measured `I_f` notes, bench multimeter current-check procedure, and the complete visual status pattern & priority table (including the BLE pairing quick-blink burst)—and link `docs/frame-led.md` from `README.md`; verify all markdown links resolve cleanly.

## 2. Platform-Independent `FrameLed` Driver & Pattern Engine

- [x] 2.1 Create `include/frame_led.h` and `src/frame_led.cpp` implementing `FrameLedConfig`, `FrameLedOtaState`, `FrameLedInputs`, `FrameLedMode`, and `FrameLed` with configurable pin (`-1` no-op), active-high/active-low polarity, PWM resolution, hardware-safe `maxBrightness` ceiling scaling, redundant hardware PWM write suppression, strict priority arbitration (`OtaError` > `OtaUpdating` > `OtaReady` > `OtaConnecting` > `BlePairing` > `EchelonOverride` > `BleConnected` / `BleAdvertising` / `Standby`), timestamp-driven single-color waveforms (including `triggerBlePairing` `5 Hz` `100 ms`/`100 ms` `1200 ms` latch), wraparound-safe stand-by inactivity timer and wake triggers, `0x71` payload-to-brightness mapping, and injectable `pinMode`/`analogWrite` callbacks; verify clean native compilation via `pio test -e native`.
- [x] 2.2 Create `test/test_frame_led/test_main.cpp` with Unity tests covering initialization (valid pin vs. `-1`), active-high and active-low polarity inversion, `maxBrightness` ceiling enforcement, redundant PWM write suppression, all OTA/BLE/pairing/stand-by waveforms and phase resets on mode transition, priority preemption (including OTA preempting `BlePairing` and `BlePairing` flashing over an existing `BleConnected`/`EchelonOverride` state on second-client pairing), OTA error and BLE pairing latch expirations, inactivity stand-by entry/wake triggers and `uint32_t` rollover safety, and `0x71` payload mapping (all-zero, 1-byte, 2-byte, 3-byte RGB); verify all tests pass via `pio test -e native -f test_frame_led`.

## 3. Echelon BLE `0x71` LED Command Dispatch & Disconnect Reset

- [x] 3.1 Extend `EchelonSession` and `EchelonBLE` in `include/echelon_ble.h` and `src/echelon_ble.cpp` with `onLedCommand(LedCommandCallback)` and `onLedReset(LedResetCallback)`, dispatching validated `0x71` frames with `payloadLen >= 1` without emitting a `0x69f3` response, ignoring zero-length `0x71` payloads, and invoking the reset callback inside `EchelonSession::reset()` on disconnect; verify clean native compilation via `pio test -e native`.
- [x] 3.2 Add Unity tests to `test/test_echelon_ble/test_main.cpp` covering valid 1-byte and 3-byte `0x71` dispatch (confirming zero `0x69f3` response frames), rejection of malformed/bad-checksum/zero-length `0x71` frames, and LED reset callback invocation on disconnect/reset; verify all tests pass via `pio test -e native -f test_echelon_ble`.

## 4. `WifiOta` LED Hooks & `src/main.cpp` Integration

- [x] 4.1 Expose `WifiOta::getLastError()` and optional `WifiOta::onOtaProgress(LifecycleCallback)` in `include/wifi_ota.h` and `src/wifi_ota.cpp` (invoked from `ArduinoOTA` `onStart`/`onProgress` when `OTA_ENABLED=1`, and compiled as empty/no-op stubs when `OTA_ENABLED=0`), and verify error reporting in `test/test_wifi_ota/test_main.cpp` via `pio test -e native -f test_wifi_ota`.
- [x] 4.2 Integrate `FrameLed` into `src/main.cpp`: initialize `frameLed.begin(millis())` in `setup()`, wire `bikeBle.onLedCommand` and `bikeBle.onLedReset`, wire `wifiOta.onExitOta` (latching `frameLed.triggerOtaError(millis())` when `wifiOta.getLastError()[0] != '\0'`) and `wifiOta.onOtaProgress` (refreshing the `Updating` blink during synchronous flash writes), call `frameLed.triggerBlePairing(nowMs)` on BLE connection count changes and `frameLed.notifyActivity(nowMs)` on encoder changes, BLE resistance commands, and serial overrides, and call `frameLed.update(...)` on every `10 ms` loop tick (including inside the `if (wifiOta.isActive())` lockdown path); verify both `OTA_ENABLED=0` and `OTA_ENABLED=1` ESP32-C6 builds compile cleanly via `pio run -e esp32-c6-devkitc-1`.

## 5. End-to-End & Hardware Verification

- [x] 5.1 Run the full native test suite (`pio test -e native`), default serial firmware build (`pio run -e esp32-c6-devkitc-1`), and OTA-enabled build (`PLATFORMIO_BUILD_FLAGS='-DOTA_WIFI_SSID=\"test\" -DOTA_WIFI_PASSWORD=\"testpass\"' pio run -e esp32-c6-devkitc-1`) and verify all tests pass with clean builds and acceptable flash/RAM usage.
- [ ] 5.2 Verify on ESP32-C6 hardware with the frame LED connected through a conservative series resistor (`150 Ω` recommended starting value) and multimeter current check: confirm safe operating current, BLE pairing quick-blink burst on client connect/disconnect (including second-client pairing), BLE advertising slow blink vs. connected solid output, stand-by dim breathing after `60 s` inactivity and immediate wake on cadence/encoder/BLE events, Echelon `0x71` override and disconnect restore, and Wi-Fi OTA `ConnectingWifi`, `Ready`, `Updating`, and `Error` patterns.

## Workflow follow-up

- Archive the change after implementation and review requirements are satisfied (`openspec archive add-frame-status-led`).
- Verify the archived specs and delta merge result.
