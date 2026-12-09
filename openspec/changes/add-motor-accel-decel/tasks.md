# Tasks

## 1. Host-Testable Motion Profile Controller

- [x] 1.1 Create `include/motion_controller.h` and `src/motion_controller.cpp` implementing `MotionConfig`, `MotionOutput`, and `MotionController` (`update(int adc, int targetAdc, uint32_t dtMs)`, `onTargetChanged()`, `reset()`, and state getters) with soft-start acceleration (`35% -> 80%` over `250 ms`), linear distance-based + rate-limited deceleration (`120` ADC window, `150 ms` decel span), start/stop deadband hysteresis (`30` / `15` ADC), `150 ms` post-stop settle cooldown, `50 ms` reversal zero-crossing pause, safe ADC clamping (`400..1920`), and `dtMs` clamping (`<= 100 ms`). Verify compilation with zero warnings under `-Wall -Wextra` on `native` and `esp32-c6-devkitc-1`.
- [x] 1.2 Add native Unity test suite `test/test_motion_controller/test_main.cpp` covering acceleration from rest to `80%`, distance-based deceleration inside `120` ADC counts, rate-limited deceleration on sudden target jumps, hysteresis holding across `16..30` ADC counts, `150 ms` settle cooldown and immediate `onTargetChanged()` bypass, `50 ms` zero-crossing reversal pause, hard safe-limit clamping (`<= 400` / `>= 1920`), and `reset()`. Verify all tests pass via `pio test -e native -f test_motion_controller`.

## 2. Resistance Controller Integration & Diagnostics

- [x] 2.1 Integrate `MotionController` into `src/main.cpp` for `autoControlEnabled` closed-loop positioning: compute clamped loop `dtMs`, call `motionController.onTargetChanged()` on `encoder.hasChanged()` level updates, drive `motor.forward(out.speedPercent)` / `motor.reverse(out.speedPercent)` / `motor.stop()`, and call `motionController.reset()` on hard limit stops, manual override (`'f'`, `'r'`, `'s'`), OTA enter/exit, and wrong-direction/stall safety fault latches. Verify `pio run -e esp32-c6-devkitc-1` compiles and links cleanly.
- [x] 2.2 Update `[Motor]` state-transition / live motion progress serial logs and `'?'` status output in `src/main.cpp` to include the `millis()` timestamp and current commanded speed percentage (keeping periodic `200 ms` telemetry muted by default), and document the ramped `35%–80%` automatic PWM range in `docs/pinouts.md`. Verify log formatting compiles cleanly in `esp32-c6-devkitc-1` and `docs/pinouts.md` matches implemented constants.

## 3. Verification

- [x] 3.1 Run the full native unit test suite (`pio test -e native`) and full ESP32-C6 firmware build (`pio run -e esp32-c6-devkitc-1`) after all edits and confirm 0 failures and 0 errors.
- [ ] 3.2 Flash firmware to the ESP32-C6 bike controller and verify via `115200`-baud serial monitor during encoder, FTMS Simulation, and FTMS ERG changes that the motor accelerates smoothly, decelerates cleanly into target, and settles without `s -> r` / `r -> s` chattering or `[SAFETY]` false-trips.

## Workflow follow-up

- Run `openspec sync-specs` / `openspec archive` once implementation and hardware verification are complete.
