# Proposal

## Why

The exercise bike has an existing single-color frame LED that is currently unused by the ESP32-C6 firmware, leaving riders with no visual feedback about whether the bike is in stand-by, advertising or connected over Bluetooth, or running a Wi-Fi OTA update (when the motor is locked out). Driving this LED with PWM brightness and distinct blink/breathing patterns—plus honoring Echelon BLE `0x71` LED commands when an Echelon app is connected—gives immediate at-a-glance status without requiring a serial monitor or BLE inspection tool.

## What Changes

- Add a `frame-status-led` capability (`include/frame_led.h`, `src/frame_led.cpp`) for driving the bike frame's single-color LED via a single ESP32-C6 PWM-capable GPIO (`FRAME_LED_PIN` in `include/pins.h`, supporting `-1` to disable when unwired):
  - Support configurable output polarity (`activeHigh`, default `true`), configurable PWM resolution (default 8-bit), and a configurable hardware-safe maximum PWM duty cap (`maxBrightness`) so current/brightness can be safely bounded for the frame LED (~2.4 V turn-on, bright around ~2.7 V) alongside a series current-limiting resistor or transistor driver circuit.
  - Implement a non-blocking, timestamp-driven visual pattern engine and state-priority resolver covering:
    - **Wi-Fi OTA states** (highest priority): distinct patterns for `Error` (latched briefly after an OTA failure so transient errors are visible), `Updating` (rapid blink serviced during flash progress), `Ready` (double-blink heartbeat), and `ConnectingWifi` (medium blink).
    - **Echelon BLE `0x71` override** (below OTA priority, while an Echelon client is connected): honors Echelon `0x71` LED commands mapped onto single-color off/brightness output and automatically releases the override on Echelon disconnect.
    - **BLE status**: transient quick-blink burst (`~1200 ms`, `100 ms` on / `100 ms` off) on pairing-related transitions (client connect, including a 2nd/3rd device pairing while already connected, or disconnect returning to advertising), settling into steady solid illumination when a BLE client is connected (and awake/active) or slow periodic blink when awake and advertising with no BLE client connected.
    - **Stand-by / idle**: after a configurable inactivity timeout (no cadence, no encoder/resistance activity, and no active workout streaming), transitions to a dim slow breathing pulse (or off if configured) to indicate low-activity stand-by without distracting brightness.
  - Skip redundant hardware PWM writes when the computed output duty cycle is unchanged, and support injectable hardware writer callbacks (`pinMode`, `analogWrite`) so all pattern math, priority transitions, standby timers, and `0x71` overrides are unit-tested on `[env:native]`.
- Extend `echelon-ble` (`include/echelon_ble.h`, `src/echelon_ble.cpp`) to dispatch validated `0x71` (`SET_LED_COLOR`) frames with non-empty payloads via an `onLedCommand` callback and clear the LED override via disconnect/session reset when the Echelon client disconnects.
- Integrate `FrameLed` into `src/main.cpp` and add lightweight `WifiOta` hooks (`getLastError()` and optional `onOtaProgress` tick callback) so the LED reflects OTA `Error` latches and stays animated during synchronous `ArduinoOTA` flash transfers.
- Add a dedicated hardware and status specification document (`docs/frame-led.md`) capturing the frame LED's measured electrical characteristics (`~2.4–2.7 V`), external drive circuit schematics and resistor/current calculations (direct `3.3 V` GPIO + series resistor and low-side NPN/N-MOSFET driver options), bench current-check procedure, harness/connector notes, and status pattern table; add `FRAME_LED_PIN` to `docs/pinouts.md` and link `docs/frame-led.md` from both `docs/pinouts.md` and `README.md`.

## Capabilities

### New Capabilities
- `frame-status-led`: Single-color PWM frame status LED driver, hardware-safe brightness ceiling, priority-based pattern engine (Wi-Fi OTA states, BLE pairing-activity quick blink, Echelon `0x71` override, BLE connected/advertising status, and inactivity stand-by breathing), redundant-write suppression, and native host-testable hardware writer injection.

### Modified Capabilities
- `echelon-ble`: Dispatch validated `0x71` (`SET_LED_COLOR`) frames with non-empty payloads to an application callback and notify/clear active LED overrides when the Echelon client session resets on disconnect.

## Impact

- **Firmware / Code & Docs**:
  - New files: `include/frame_led.h`, `src/frame_led.cpp`, `test/test_frame_led/test_main.cpp`, `docs/frame-led.md`.
  - Modified files: `include/pins.h`, `include/echelon_ble.h`, `src/echelon_ble.cpp`, `include/wifi_ota.h`, `src/wifi_ota.cpp`, `src/main.cpp`, `test/test_echelon_ble/test_main.cpp`, `docs/pinouts.md`, `README.md`.
- **Hardware / Wiring**:
  - Assigns one free, non-strapping, LEDC-capable ESP32-C6 GPIO (`GPIO 10` as default `FRAME_LED_PIN`, overridable or `-1` when unwired).
  - Requires an external series current-limiting resistor (e.g., `100–220 Ω` for direct 3.3 V GPIO drive, or a low-side NPN/MOSFET stage if the LED draws more than ~15 mA) to protect the ~2.4–2.7 V frame LED and ESP32-C6 pin; full circuit specifications and bench bring-up checks are documented in `docs/frame-led.md`.
- **Dependencies**: Uses built-in ESP32 Arduino PWM (`analogWrite` / LEDC) already used by `Motor`; no new PlatformIO libraries required.
- **Testing**: Pure C++ pattern evaluation, priority arbitration, stand-by timeout transitions, `0x71` payload mapping, and redundant-write suppression will be unit-tested on `[env:native]` via Unity (`test_frame_led` and `test_echelon_ble`), plus ESP32-C6 firmware build checks (`OTA_ENABLED=0` and `OTA_ENABLED=1`).
