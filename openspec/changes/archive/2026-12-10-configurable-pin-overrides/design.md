# Design

## Approach: `DEFAULT_*` Macros + `#ifndef` Guards in `include/pins.h`

Currently, `include/pins.h` declares each pin directly as `constexpr uint8_t` or `constexpr int` inside `#if defined(ARDUINO_XIAO_ESP32S3)` / `#elif defined(ARDUINO_XIAO_ESP32C6)` / `#else`. Passing `-DFRAME_LED_PIN=-1` via PlatformIO `build_flags` causes a syntax error (`constexpr int -1 = 10;`).

To support zero-friction `-D<PIN_NAME>=<value>` overrides while preserving clean typed `constexpr` constants when not overridden:

1. **Board default table**: Define `DEFAULT_POT_PIN`, `DEFAULT_PIN_AIN1`, `DEFAULT_PIN_AIN2`, `DEFAULT_PIN_PWM`, `DEFAULT_PIN_STBY`, `DEFAULT_ENC_PIN_A`, `DEFAULT_ENC_PIN_B`, `DEFAULT_ENC_PIN_SW`, `DEFAULT_CADENCE_PIN`, `DEFAULT_FRAME_LED_PIN`, `DEFAULT_SCREEN_PWR_PIN`, and `DEFAULT_BUZZER_PIN` inside the existing `#if defined(ARDUINO_XIAO_ESP32S3)` / `#elif defined(ARDUINO_XIAO_ESP32C6)` / `#else` blocks.
2. **Override-aware declarations**: For each pin, guard the `constexpr` definition with `#ifndef`:
   ```cpp
   #ifndef POT_PIN
   constexpr uint8_t POT_PIN = DEFAULT_POT_PIN;
   #endif
   ```
   - When no `-D` flag is provided, code sees a typed `constexpr` constant with the exact board default.
   - When `-D<PIN_NAME>=<value>` is provided in `build_flags`, the `#ifndef` block is skipped and every call site uses the overridden integer literal.
   - `PIN_PWM` and `PIN_STBY` use `constexpr int` (matching `Motor`'s `int pwmPin = kNoPwmPin` and `int standbyPin = kNoStandbyPin` constructor parameters) so `-1` is a valid, warning-free value.
3. **Compile-time validation**: Follow the declarations with `static_assert` checks:
   - Required pins (`POT_PIN`, `PIN_AIN1`, `PIN_AIN2`, `ENC_PIN_A`, `ENC_PIN_B`, `CADENCE_PIN`): `>= 0`
   - Optional pins (`PIN_PWM`, `PIN_STBY`, `ENC_PIN_SW`, `FRAME_LED_PIN`, `SCREEN_PWR_PIN`, `BUZZER_PIN`): `>= -1`

## PlatformIO Override Ergonomics

- `platformio.ini` already has `extra_configs = platformio_override.ini` and `extends = env:<base>` on every `-ota` environment.
- Defining `build_flags` under `[env:esp32-c6-devkitc-1]` or `[env:seeed_xiao_esp32s3]` in `platformio_override.ini` automatically applies to both the USB environment and its `-ota` counterpart.
- Note: In PlatformIO, if a user defines `build_flags` in `platformio_override.ini` on an environment that already has `build_flags` in `platformio.ini`, PlatformIO merges/appends or overrides depending on section syntax; none of the ESP32 environments in `platformio.ini` currently define `build_flags`, so `build_flags = ...` in `platformio_override.ini` works cleanly without clobbering anything.
- `platformio_override.ini.example` will show:
  - Optional `[platformio] default_envs = esp32-c6-devkitc-1` (commented out) for local dev-board work.
  - Commented-out pin override examples (especially `-DFRAME_LED_PIN=-1`, `-DSCREEN_PWR_PIN=-1`, `-DBUZZER_PIN=-1`, plus a remapping example like `-DPOT_PIN=2`) under `[env:esp32-c6-devkitc-1]`, along with a brief note that the same pattern works under `[env:seeed_xiao_esp32s3]` or `[env:seeed_xiao_esp32c6]`.

## Testing Strategy

- Add `test/test_pins/test_main.cpp` under the `native` test environment:
  - Test default fallback (`esp32-c6-devkitc-1`) pin values when no macros are defined.
  - Test compile-time overrides (including `-1` for optional peripherals and custom GPIO numbers for required pins) in an isolated test helper/header inclusion check so both default and overridden paths are verified by `pio test -e native`.
- Verify firmware builds for `seeed_xiao_esp32s3` and `esp32-c6-devkitc-1` (both default and with `PLATFORMIO_BUILD_FLAGS="-DFRAME_LED_PIN=-1 -DSCREEN_PWR_PIN=-1 -DBUZZER_PIN=-1"`).
