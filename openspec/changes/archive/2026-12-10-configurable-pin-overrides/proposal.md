# Proposal

## Why

The firmware supports multiple board targets (`seeed_xiao_esp32s3` as default, `seeed_xiao_esp32c6`, and `esp32-c6-devkitc-1`) via `include/pins.h`, and already uses gitignored `platformio_override.ini` for local per-environment `build_flags` (such as Wi-Fi OTA credentials). However, all GPIO constants in `include/pins.h` are hardcoded `constexpr` definitions that cannot be overridden via `-D` flags without editing tracked source files. When developing on a breadboard/dev board (e.g., `esp32-c6-devkitc-1` while waiting on carrier PCB fabrication) with unwired optional peripherals (`FRAME_LED_PIN`, `SCREEN_PWR_PIN`, `BUZZER_PIN`) or custom wiring, developers need a clean, gitignored way to override or disable pins in `platformio_override.ini`.

## What Changes

- **Compile-Time Pin Overrides (`include/pins.h`)**:
  - Refactor board-specific pin tables (`ARDUINO_XIAO_ESP32S3`, `ARDUINO_XIAO_ESP32C6`, and `esp32-c6-devkitc-1` fallback) into `DEFAULT_*` macros.
  - Guard each public pin constant (`POT_PIN`, `PIN_AIN1`, `PIN_AIN2`, `PIN_PWM`, `PIN_STBY`, `ENC_PIN_A`, `ENC_PIN_B`, `ENC_PIN_SW`, `CADENCE_PIN`, `FRAME_LED_PIN`, `SCREEN_PWR_PIN`, `BUZZER_PIN`) with `#ifndef` so any pin can be overridden via `-D<PIN_NAME>=<value>` in `platformio_override.ini` or `PLATFORMIO_BUILD_FLAGS`.
  - Change default `PIN_PWM` and `PIN_STBY` types from `uint8_t` to `int` so optional motor pins cleanly accept `-1` (matching `Motor::kNoPwmPin` / `Motor::kNoStandbyPin`).
  - Add compile-time `static_assert` checks rejecting negative values for required pins (`POT_PIN`, `PIN_AIN1`, `PIN_AIN2`, `ENC_PIN_A`, `ENC_PIN_B`, `CADENCE_PIN`) and values `< -1` for optional pins.
- **Override Template & Documentation (`platformio_override.ini.example`, `docs/pinouts.md`)**:
  - Document optional `[platformio] default_envs` override and commented-out `-D<PIN_NAME>=...` examples in `platformio_override.ini.example` (including disabling unwired peripherals with `-1` and noting inheritance by `-ota` environments).
  - Add a short pin-override section to `docs/pinouts.md`.
- **Unit Tests (`test/test_pins/test_main.cpp`)**:
  - Add native unit tests verifying default pin resolution and compile-time override behavior (including disabling optional pins with `-1`).

## Capabilities

### New Capabilities
- `pin-configuration`: Compile-time GPIO pin selection per board target with per-pin `-D` overrides via `platformio_override.ini` / `PLATFORMIO_BUILD_FLAGS` and compile-time validation of required vs. optional pins.

### Modified Capabilities
- None. Existing board pin contracts (including `controller-pcb`'s `ARDUINO_XIAO_ESP32S3` defaults) remain unchanged when no overrides are defined.
