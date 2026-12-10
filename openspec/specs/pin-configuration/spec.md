# pin-configuration Specification

## Purpose

Defines compile-time GPIO pin assignments per supported board target (`seeed_xiao_esp32s3`, `seeed_xiao_esp32c6`, and `esp32-c6-devkitc-1`) with per-pin `-D` overrides via `platformio_override.ini` or `PLATFORMIO_BUILD_FLAGS` and compile-time validation of required vs. optional pins.

## Requirements

### Requirement: Board-specific default GPIO pin tables
`include/pins.h` SHALL define board-specific default GPIO assignments for `ARDUINO_XIAO_ESP32S3`, `ARDUINO_XIAO_ESP32C6`, and the fallback `esp32-c6-devkitc-1` target. When no compile-time override flags are supplied, every pin constant (`POT_PIN`, `PIN_AIN1`, `PIN_AIN2`, `PIN_PWM`, `PIN_STBY`, `ENC_PIN_A`, `ENC_PIN_B`, `ENC_PIN_SW`, `CADENCE_PIN`, `FRAME_LED_PIN`, `SCREEN_PWR_PIN`, `BUZZER_PIN`) SHALL resolve to the exact default value for the active board target.

#### Scenario: Building without pin overrides preserves board defaults
- **WHEN** the firmware is compiled for `seeed_xiao_esp32s3`, `seeed_xiao_esp32c6`, or `esp32-c6-devkitc-1` without any `-D<PIN_NAME>=...` flags in `platformio_override.ini` or `PLATFORMIO_BUILD_FLAGS`
- **THEN** all 12 pin constants in `include/pins.h` resolve to that board's documented default GPIO numbers (identical to the pre-change pinout)

### Requirement: Per-pin compile-time overrides via PlatformIO build flags
Every pin constant in `include/pins.h` SHALL support independent compile-time overriding via preprocessor macros (`-D<PIN_NAME>=<value>`) supplied in `platformio_override.ini` (`build_flags`) or `PLATFORMIO_BUILD_FLAGS`, without modifying tracked source files.

#### Scenario: Disabling unwired optional peripherals on a dev board
- **WHEN** a developer adds `-DFRAME_LED_PIN=-1`, `-DSCREEN_PWR_PIN=-1`, and/or `-DBUZZER_PIN=-1` under `[env:esp32-c6-devkitc-1]` in `platformio_override.ini`
- **THEN** the overridden pin constants evaluate to `-1` (disabling those peripheral drivers), while all non-overridden pins retain their `esp32-c6-devkitc-1` defaults

#### Scenario: Remapping individual GPIOs on custom wiring
- **WHEN** a developer passes `-DPOT_PIN=<gpio>` or `-DCADENCE_PIN=<gpio>` via `build_flags` in `platformio_override.ini`
- **THEN** `POT_PIN` or `CADENCE_PIN` evaluates to `<gpio>` across `src/main.cpp` and firmware components without macro-expansion syntax errors

#### Scenario: OTA environments inherit base environment pin overrides
- **WHEN** pin override `build_flags` are defined under a base environment (e.g., `[env:esp32-c6-devkitc-1]` or `[env:seeed_xiao_esp32s3]`) in `platformio_override.ini`
- **THEN** the corresponding `-ota` environment (`extends = env:<base>`) builds with the same pin overrides

### Requirement: Compile-time validation of pin override values
`include/pins.h` SHALL enforce compile-time `static_assert` checks so invalid negative pin values fail fast during compilation:
- Required pins (`POT_PIN`, `PIN_AIN1`, `PIN_AIN2`, `ENC_PIN_A`, `ENC_PIN_B`, `CADENCE_PIN`) SHALL require values `>= 0`.
- Optional pins (`PIN_PWM`, `PIN_STBY`, `ENC_PIN_SW`, `FRAME_LED_PIN`, `SCREEN_PWR_PIN`, `BUZZER_PIN`) SHALL require values `>= -1` (where `-1` disables the pin/feature).

#### Scenario: Rejecting negative value on a required pin
- **WHEN** a build defines `-DCADENCE_PIN=-1`
- **THEN** compilation fails with a descriptive `static_assert` error

#### Scenario: Rejecting out-of-range sentinel on an optional pin
- **WHEN** a build defines `-DFRAME_LED_PIN=-2`
- **THEN** compilation fails with a descriptive `static_assert` error

### Requirement: Documented override template and pinout guidance
`platformio_override.ini.example` and `docs/pinouts.md` SHALL document how to override `default_envs` and individual pin definitions locally in gitignored `platformio_override.ini`.

#### Scenario: Developer configures dev board overrides from example template
- **WHEN** a developer copies `platformio_override.ini.example` to `platformio_override.ini`
- **THEN** the template clearly shows how to set `[platformio] default_envs` and uncomment per-pin `-D<PIN_NAME>=<value>` overrides (including `-1` to disable unwired peripherals)
