# Tasks

- [x] 1.1 Refactor `include/pins.h` to define `DEFAULT_*` macros per board (`ARDUINO_XIAO_ESP32S3`, `ARDUINO_XIAO_ESP32C6`, and `esp32-c6-devkitc-1` fallback), guard each public pin constant with `#ifndef`, use `int` for optional `PIN_PWM` and `PIN_STBY`, and add `static_assert` validation for required (`>= 0`) and optional (`>= -1`) pins.
- [x] 1.2 Update `platformio_override.ini.example` to document optional `[platformio] default_envs` override and commented-out `-D<PIN_NAME>=<value>` pin override examples (including disabling unwired peripherals with `-1`).
- [x] 1.3 Add an "Overriding Pins via `platformio_override.ini`" section to `docs/pinouts.md`.
- [x] 1.4 Add native unit tests in `test/test_pins/test_main.cpp` covering board default pin values and compile-time `-D` pin overrides (including disabling optional pins with `-1`).
- [x] 1.5 Verify `pio test -e native` passes and verify `pio run -e esp32-c6-devkitc-1` and `pio run -e seeed_xiao_esp32s3` compile cleanly both with default flags and with `PLATFORMIO_BUILD_FLAGS="-DFRAME_LED_PIN=-1 -DSCREEN_PWR_PIN=-1 -DBUZZER_PIN=-1"`.
