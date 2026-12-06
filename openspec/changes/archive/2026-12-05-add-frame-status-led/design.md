# Design

## Context

See `proposal.md` for motivation and scope, and `specs/frame-status-led/spec.md` and `specs/echelon-ble/spec.md` for normative requirements.

Current verified hardware, framework, and codebase constraints:
- **Board & GPIO availability (`include/pins.h`, `docs/pinouts.md`)**: Target board is `esp32-c6-devkitc-1` running `espressif32 @ ^8.0.0` (`framework = arduino`). Currently assigned GPIOs are `2` (`POT_PIN`), `4` (`CADENCE_PIN`), `5` (`ENC_PIN_B`), `6` (`ENC_PIN_A`), `7` (`PIN_STBY`), `19` (`PIN_AIN2`), `20` (`PIN_AIN1`), and `21` (`PIN_PWM`). Reserved pins are `GPIO 8` (onboard RGB LED), `GPIO 12/13` (native USB Serial/JTAG), `GPIO 9/15` (boot strapping), and `GPIO 16/17` (UART0). The ESP32-C6 provides 6 LEDC PWM channels, of which `Motor` currently uses 1 (`PIN_PWM` on `GPIO 21`).
- **Frame LED electrical observations**: The bike frame has a single-color LED that turns on very dimly at `~2.4 V` and is bright around `~2.7 V`; its maximum rated current and whether an internal series resistor is present are not yet verified.
- **Control loop (`src/main.cpp`)**: Runs a `10 ms` loop that samples `Potentiometer`, checks hard end-stops, updates `bleServer`, `wifiOta`, `bikeBle`, and `fitnessBle`, and early-returns inside `if (wifiOta.isActive())` before motor/encoder processing.
- **BLE & OTA hooks (`src/echelon_ble.cpp`, `src/wifi_ota.cpp`)**:
  - `EchelonSession::handleRxFrame` already validates header/length/checksum and decodes `case 0x71:` (`SET_LED_COLOR`), currently as a no-op.
  - `OtaSession::teardownToIdle()` sets `_state = State::Error` transiently while formatting/publishing `"ERROR <reason>"`, then immediately resets `_state = State::Idle` before returning; polling `wifiOta.getState()` alone in `loop()` will therefore never observe `State::Error`.
  - During an active flash upload, `ArduinoOTA.handle()` blocks `loopTask` synchronously inside `_runUpdate()`, invoking `onStart` / `onProgress` callbacks along the way.
- **Native testing (`platformio.ini`)**: Pure C++ driver/session classes (`Motor`, `EchelonSession`, `FitnessSession`, `OtaSession`) inject hardware/transport callbacks so `[env:native]` (`-std=c++17`) runs deterministic Unity unit tests without Arduino headers.

## Goals / Non-Goals

**Goals:**
- Provide a clean, host-testable single-color PWM LED driver and pattern controller (`FrameLed`) with configurable pin, polarity, resolution, brightness cap, and standby timing.
- Give the user clear, safe hardware circuit guidance for driving the `~2.4–2.7 V` frame LED from an ESP32-C6 `3.3 V` GPIO without risking overcurrent damage.
- Ensure every OTA state—including transient OTA errors and synchronous `Updating` flash writes—is visibly indicated on the frame LED.
- Honor Echelon BLE `0x71` commands while connected (below OTA priority) and cleanly restore firmware status patterns on disconnect.

**Non-Goals:**
- Multicolor RGB or addressable WS2812B/NeoPixel LED protocols (the bike frame LED is single-color).
- Visualizing cadence zones, resistance level, power zones, or motor end-stop states on the LED.
- Persisting LED preferences or `0x71` state in NVS across reboots.
- Blocking `delay()`-based blink routines.

## Decisions

### 1. GPIO Assignment & Durable Hardware Specifications (`include/pins.h`, `docs/frame-led.md`, `docs/pinouts.md`, `README.md`)
- **Decision**: Assign `constexpr int FRAME_LED_PIN = 10;` in `include/pins.h` (a free, non-strapping, LEDC-capable GPIO on `esp32-c6-devkitc-1`; setting `-1` disables hardware writes cleanly for unwired builds). Place the durable hardware specification in a dedicated **`docs/frame-led.md`** (mirroring `docs/wifi-ota.md`), keep `docs/pinouts.md` focused on the GPIO summary table and concise Device Details entry with a link to `docs/frame-led.md`, and add a top-level doc link in `README.md`.
- **Hardware Specifications & Recommended External Circuits (authored in `docs/frame-led.md`)**:
  - **Measured electrical characteristics**: Single-color frame LED, very dim turn-on around `~2.4 V`, bright around `~2.7 V`; maximum rated forward current (`I_f`) and presence of any internal series resistor are unverified, so connecting it directly to a `3.3 V` GPIO without current limiting risks excessive current through both the LED and the ESP32-C6 pin.
  - **Option A — Direct GPIO with series resistor (recommended starting point for standard indicator LEDs `<= 15 mA`)**:
    `GPIO 10 ---> [150 Ω resistor (start with 100–220 Ω)] ---> Frame LED (+)`, `Frame LED (-) ---> GND` (`activeHigh = true`).
    With `V_OH ≈ 3.3 V` and `V_f ≈ 2.7 V`, `150 Ω` limits peak current to `~4 mA` (`100 Ω` → `~6 mA`, and `<= 9 mA` even at `2.4 V`), which is conservative and safe for both the LED and the ESP32-C6 GPIO. Current can be measured on the bench and the resistor adjusted if more brightness is desired.
  - **Option B — Low-side NPN / logic-level N-MOSFET driver (if bench measurement shows LED requires `> 15 mA` or a `5 V`/`12 V` rail)**:
    `GPIO 10 ---> [1 kΩ] ---> NPN/N-MOSFET` switching the LED cathode to `GND` with an appropriate current-limiting resistor on the supply rail (`activeHigh = true`; or `activeHigh = false` if using an inverting high-side driver).
  - **Harness / bench bring-up & status reference**: `docs/frame-led.md` will also include a dedicated section for recording the bike frame LED harness pinout and measured `I_f`, a step-by-step multimeter current-check procedure, and the complete visual status pattern & priority table.
- **Software brightness ceiling**: `FrameLed::Config::maxBrightness` defaults to `200` (out of `255` on 8-bit PWM) to cap average duty cycle conservatively. `docs/frame-led.md` will explicitly note that PWM limits *average* current while the external series resistor is required to limit *peak* instantaneous current.
- **Alternative considered**: Putting full circuit schematics, resistor calculations, and bring-up procedures inside `docs/pinouts.md` or leaving them only in `design.md`. Rejected because `design.md` is archived after implementation and `docs/pinouts.md` is a concise pin/connector reference; a dedicated `docs/frame-led.md` matches the existing `docs/wifi-ota.md` pattern. Reusing `GPIO 8` (onboard RGB LED) was also rejected because `GPIO 8` is reserved for the devkit's onboard WS2812 LED and is not routed to the bike frame LED harness.

### 2. Platform-Independent `FrameLed` Driver & Pattern Engine (`include/frame_led.h`, `src/frame_led.cpp`)
- **Decision**: Implement `FrameLed` as a standalone pure-C++ module following the `Motor` driver pattern (`include/motor.h`):
  - **Hardware abstraction**: Uses `PinModeFn` (`void (*)(uint8_t pin, uint8_t mode)`) and `AnalogWriteFn` (`void (*)(uint8_t pin, int value)`), defaulting to Arduino `pinMode`/`analogWrite` under `#ifdef ARDUINO` and no-ops on native builds, overridable via `setHardwareWriters(...)`.
  - **Configuration struct (`FrameLedConfig`)**:
    - `int pin = -1` (disabled when `< 0`)
    - `bool activeHigh = true`
    - `uint8_t pwmResolutionBits = 8` (defaults to 8 if `0`)
    - `uint8_t maxBrightness = 200` (`0..255` ceiling applied to all logical outputs)
    - `uint8_t standbyPeakBrightness = 32` (`0..255` peak for stand-by breathing; `0` means LED off in stand-by)
    - `uint32_t standbyTimeoutMs = 60000` (60 seconds of inactivity)
    - `uint32_t otaErrorLatchMs = 5000` (5-second error burst after an OTA failure)
    - `uint32_t blePairingLatchMs = 1200` (1.2-second quick-blink burst on BLE connect/disconnect transitions)
  - **Decoupled input snapshot (`FrameLedInputs`)**:
    - `FrameLedOtaState otaState` (`Idle`, `ConnectingWifi`, `Ready`, `Updating`) — avoids coupling `frame_led.h` to `wifi_ota.h` compile-time macros.
    - `bool bleConnected` (`bleServer.getConnectedCount() > 0`)
    - `bool echelonConnected` (`bikeBle.isConnected()`)
    - `bool activityDetected` (cadence `rpm > 0` or active BLE workout streaming; instantaneous events like encoder turns or BLE connection transitions call `notifyActivity(nowMs)`)
  - **Event triggers**: `triggerOtaError(uint32_t nowMs)` latches `OtaError` for `otaErrorLatchMs`; `triggerBlePairing(uint32_t nowMs)` latches `BlePairing` for `blePairingLatchMs` and also refreshes `_lastActivityMs = nowMs` so pairing events always wake the LED from stand-by.
  - **Redundant write suppression**: Tracks `_initialized` and `_lastWrittenRawPwm`. `begin(nowMs)` always configures `OUTPUT` and writes logical off unconditionally; subsequent `update(...)` calls invoke `analogWriter_` only when the newly computed raw PWM differs from `_lastWrittenRawPwm`.
- **Rationale**: Keeps LED timing, priority resolution, polarity inversion, brightness capping, and write suppression 100% deterministic and unit-testable on `[env:native]` with zero Arduino dependencies.

### 3. Priority Hierarchy & Single-Color Pattern Waveforms
- **Decision**: Resolve the active `FrameLedMode` on every `update(nowMs, inputs)` call in strict descending priority:
  1. `OtaError` (active while `(nowMs - _otaErrorStartMs) < config.otaErrorLatchMs` after `triggerOtaError(nowMs)`): `1000 ms` cycle with three `80 ms` bright pulses (`0..80`, `160..240`, `320..400` at `255`; `400..1000` at `0`).
  2. `OtaUpdating` (`inputs.otaState == Updating`): `250 ms` cycle (`4 Hz`: `0..125` at `255`, `125..250` at `0`).
  3. `OtaReady` (`inputs.otaState == Ready`): `1500 ms` double-blink heartbeat (`0..120` at `255`, `120..240` at `0`, `240..360` at `255`, `360..1500` at `0`).
  4. `OtaConnecting` (`inputs.otaState == ConnectingWifi`): `500 ms` cycle (`2 Hz`: `0..250` at `255`, `250..500` at `0`).
  5. `BlePairing` (active while `(nowMs - _blePairingStartMs) < config.blePairingLatchMs` after `triggerBlePairing(nowMs)`): `200 ms` cycle (`5 Hz`: `0..100` at `255`, `100..200` at `0`) — 6 quick confirmation flashes on BLE connect/disconnect transitions, including when a 2nd/3rd client pairs while another client is already connected.
  6. `EchelonOverride` (`inputs.echelonConnected && _echelonOverrideActive`): solid at `_echelonOverrideBrightness` (`0..255`).
  7. Awake BLE status (`inputs.activityDetected || (nowMs - _lastActivityMs) < config.standbyTimeoutMs`):
     - `BleConnected` (`inputs.bleConnected`): solid at `255`.
     - `BleAdvertising` (`!inputs.bleConnected`): `2000 ms` slow single blink (`0..500` at `255`, `500..2000` at `0`).
  8. `Standby` (when `!inputs.activityDetected` and `(nowMs - _lastActivityMs) >= config.standbyTimeoutMs`): `4000 ms` smooth integer breathing wave (`0 -> standbyPeakBrightness -> 0`, using a piecewise quadratic/triangle curve with zero floating-point trig; if `standbyPeakBrightness == 0`, constant `0`).
  - Stand-by gating ensures the LED dims cleanly after `standbyTimeoutMs` of inactivity (no cadence, no encoder/resistance input, no active workout streaming, no OTA, and no active Echelon `0x71` override), whether a BLE device was left passively connected or disconnected, while any BLE connect/disconnect calls `triggerBlePairing(nowMs)` to wake immediately and show pairing confirmation followed by the new BLE status.
  - All raw PWM values are computed via integer rounding:
    - `scaledLogical = (logicalBrightness * maxBrightness + 127) / 255`
    - `scaledPwm = (scaledLogical * maxRawPwm + 127) / 255` (for 8-bit `maxRawPwm == 255`, this simplifies directly to `scaledLogical`)
    - `rawPwm = activeHigh ? scaledPwm : (maxRawPwm - scaledPwm)`
  - Whenever the resolved `FrameLedMode` changes, `_modeEnteredMs = nowMs` so every new blink/breathing pattern starts cleanly from phase `0`.
- **Rationale**: Every state has a distinct cadence/rhythm on a single-color LED (triple-burst, 4 Hz fast OTA, double-pulse, 2 Hz medium, transient 5 Hz pairing burst, solid, 0.5 Hz slow blink, 0.25 Hz dim breath), and integer phase math avoids floating-point overhead and handles 32-bit `millis()` wraparound cleanly.
- **Alternative considered**: Using a hardware FreeRTOS timer or separate task to animate the LED. Rejected because `loop()` already runs at `100 Hz` (`10 ms` tick), which is more than sufficient for smooth `4000 ms` breathing and `80 ms`/`100 ms`/`125 ms` blinks without extra stack/synchronization complexity (except during synchronous `ArduinoOTA` flash writes, addressed in Decision 5).

### 4. Echelon BLE `0x71` Dispatch & Single-Color Mapping (`include/echelon_ble.h`, `src/echelon_ble.cpp`)
- **Decision**:
  - Add `using LedCommandCallback = std::function<void(const uint8_t* payload, size_t payloadLen)>;` and `using LedResetCallback = std::function<void()>;` to `EchelonSession` and forward registration methods `onLedCommand(...)` / `onLedReset(...)` on `EchelonBLE`.
  - In `EchelonSession::handleRxFrame()`, `case 0x71:`: because `isValidFrame` (header `0xF0`, length `rx[2] + 4`, 8-bit checksum) already ran above the `switch`, check `rx[2] >= 1` and invoke `_ledCallback(rx + 3, rx[2])` without emitting a `0x69f3` response. Ignore `rx[2] == 0`.
  - In `EchelonSession::reset()` (invoked on Echelon client disconnect via `EchelonBLE::update()`), invoke `_ledResetCallback()` if registered so `FrameLed::clearEchelonOverride()` runs on `loopTask` (never inside a NimBLE callback).
  - In `FrameLed::mapEchelonPayload(const uint8_t* payload, size_t len)`:
    - If `payload == nullptr || len == 0`, ignore (no change).
    - If every byte in `payload[0..len-1]` is `0x00`, map to logical brightness `0` (LED off).
    - If `len >= 3`, take `peak = max(payload[0], max(payload[1], payload[2]))` and clamp to `[kMinVisibleOverride (32), 255]` so pure single-channel colors like blue `{0x00, 0x00, 0xFF}` remain bright rather than dim under luma weighting, while dim RGB values remain visibly lit.
    - If `len == 1` or `len == 2` with any non-zero byte, map to `255` (full active brightness within `maxBrightness`).
- **Rationale**: Keeps protocol parsing inside `EchelonSession` (thread-safe on `loopTask`, unit-tested in `test_echelon_ble`) and keeps visual mapping inside `FrameLed` (unit-tested in `test_frame_led`). Using `max(R, G, B)` handles both 1-byte Echelon mode indexes and 3-byte RGB commands cleanly on single-color hardware while preserving raw payload bytes if RGB hardware is ever added later.

### 5. `WifiOta` Hooks for Error Latch & Synchronous Flash Animation (`include/wifi_ota.h`, `src/wifi_ota.cpp`)
- **Decision**:
  - Expose `const char* getLastError() const` on `WifiOta` (returning `_session.getLastError()` when `OTA_ENABLED=1` and `""` when `OTA_ENABLED=0`). Inside `main.cpp`'s existing `wifiOta.onExitOta` callback, if `wifiOta.getLastError()[0] != '\0'`, call `frameLed.triggerOtaError(millis())`.
  - Add an optional `onOtaProgress(LifecycleCallback cb)` hook on `WifiOta` (invoked from `ArduinoOTA.onStart` and `ArduinoOTA.onProgress` on `loopTask`, no-op when `OTA_ENABLED=0`). In `main.cpp`, register a lightweight lambda that calls `frameLed.update(millis(), ...)` with `FrameLedOtaState::Updating` so the `4 Hz` blink keeps toggling smoothly during blocking `ArduinoOTA.handle()` flash writes.
- **Rationale**: Solves two real ESP32-C6 runtime edge cases discovered in `src/wifi_ota.cpp` (transient `State::Error` inside `teardownToIdle()`, and synchronous `_runUpdate()` blocking `loop()`) with minimal API surface and zero changes to OTA BLE protocol behavior.

### 6. Main Controller Integration (`src/main.cpp`)
- **Decision**:
  - Instantiate `FrameLed` in `src/main.cpp` using `FRAME_LED_PIN` and call `frameLed.begin(millis())` during `setup()`.
  - Register `bikeBle.onLedCommand(...)` -> `frameLed.setEchelonOverride(payload, len, millis())`, `bikeBle.onLedReset(...)` -> `frameLed.clearEchelonOverride()`, and `wifiOta.onOtaProgress(...)` -> immediate `Updating` LED refresh.
  - Inside `loop()`, build a helper `updateFrameLed(uint32_t nowMs, bool activityDetected)` called on every tick—including inside the `if (wifiOta.isActive())` early-return path before `delay(10); return;`.
  - Track `prevBleConnectedCount` to call `frameLed.triggerBlePairing(nowMs)` on any BLE connect/disconnect transition (which also refreshes stand-by activity), and call `frameLed.notifyActivity(nowMs)` on encoder changes, BLE target resistance commands, and serial manual overrides. Pass `activityDetected = (cadenceSnap.rpm > 0) || bikeBle.isStreamingEnabled()`.
- **Rationale**: Calling `updateFrameLed` in both the OTA lockdown early-return and the normal loop path guarantees responsive `100 Hz` LED updates across all operating states without interfering with the hard potentiometer safety cutoff at the top of `loop()`.

## Risks / Trade-offs

- **[Risk] Frame LED overcurrent if connected directly to `GPIO 10` without a series resistor** → Mitigation: Document the mandatory external current-limiting resistor (`100–220 Ω` starting range) and low-side transistor alternative in `docs/frame-led.md`, default `maxBrightness = 200`, and include a bench current-check step in `tasks.md`.
- **[Risk] `ArduinoOTA.handle()` blocks `loop()` during flash writes, which could freeze the `Updating` blink** → Mitigation: Invoke `frameLed.update(...)` via `WifiOta::onOtaProgress` on `onStart` and `onProgress` callbacks so the `4 Hz` blink updates continuously while receiving flash packets.
- **[Risk] Echelon app versions may vary `0x71` payload length (1-byte index vs. 3-byte RGB)** → Mitigation: Support 1-byte, 2-byte, and 3+-byte payloads cleanly with all-zero = off and `max(R, G, B)` for RGB, while keeping serial hex packet logs (`ENABLE_BLE_PACKET_LOGS`) active so real app frames can be observed and tuned easily if needed.
- **[Risk] ESP32-C6 LEDC channel contention with `Motor`** → Mitigation: ESP32-C6 has 6 LEDC channels; `Motor` (`GPIO 21`) and `FrameLed` (`GPIO 10`) use only 2 total via Arduino-ESP32's automatic per-pin LEDC channel allocation in `analogWrite()`.

## Open Questions

- Exact forward current (`I_f`) and whether the bike's LED assembly includes an onboard series resistor — can be safely verified on the bench with a multimeter and a conservative `150 Ω` series resistor during hardware bring-up without affecting firmware specs, architecture, or task breakdown.
