# Proposal

## Why

Currently, automatic closed-loop resistance control in `src/main.cpp` drives the motor at a flat `80%` PWM whenever `|targetADC - adc| > 25` and cuts straight to `Stopped` (`STBY = LOW`, coasting) at `±25`. Observed bike telemetry shows that abrupt full-speed stops cause ~50 ADC counts of forward overshoot/coasting (settling at `Err: -26..-30`), immediately triggering 2–4 reverse micro-pulse chattering cycles (`s -> r` / `r -> s`), while instantaneous `0% -> 80%` starts introduce mechanical jolts and ~15–20 counts of motor-on ADC sag.

## What Changes

- Introduce a host-testable closed-loop motion speed controller (`MotionController`) that adds acceleration and deceleration ramping for automatic resistance positioning:
  - **Time-based soft-start acceleration**: When starting from rest, ramp PWM speed smoothly from a configurable breakaway minimum (`35.0%`) up to cruising speed (`80.0%`) over `250 ms` (`accelDurationMs`).
  - **Distance-based + rate-limited deceleration**: Inside a configurable deceleration window (`120` ADC counts ≈ 2.4 resistance levels of `targetADC`), smoothly taper target speed linearly from `80.0%` down to `35.0%` (`minSpeedPercent`) as the carriage approaches the target, bounded by a rate-limited deceleration ramp (`150 ms` full-span) to eliminate coasting overshoot.
  - **Controlled direction reversal**: When `targetADC` crosses to the opposite direction while the motor is running, pause briefly through `Stopped` (`50 ms` zero-crossing pause) before accelerating in the new direction rather than slamming instantaneously between `80%` Forward and `80%` Reverse.
  - **Start/stop deadband hysteresis and post-stop settle cooldown**: Separate `startDeadbandAdc` (`30`, below 1 resistance level ≈ `49` ADC counts) from `stopDeadbandAdc` (`15`), and hold `Stopped` for a brief post-stop settle window (`150 ms`)—cleared immediately if a new target level is commanded—so transient motor-off rail recovery and minor coasting do not re-trigger `s -> r` chatter.
  - **Uncompromised immediate hard stops**: Hard software travel limits (`MIN_SAFE_ADC = 400`, `MAX_SAFE_ADC = 1920`), OTA lockdown, safety watchdog faults, and manual serial `'s'` overrides bypass deceleration and stop immediately. Manual `'f'`/`'r'` serial commands continue driving directly at `80%` for predictable hardware testing.
  - **Motion-profile serial diagnostics**: Include `millis()` timestamps and live commanded speed `%` in `[Motor]` transition/progress logs and `?` status output so acceleration, deceleration, and settling behavior are directly observable over serial.

## Capabilities

### New Capabilities
<!-- None: acceleration and deceleration extend existing closed-loop resistance control behavior -->

### Modified Capabilities
- `resistance-control`: Replace flat `80%` bang-bang closed-loop positioning and symmetric `±25` deadband with ramped acceleration/deceleration, hysteresis deadbands, post-stop settle cooldown, controlled direction reversals, immediate safety-stop ramp bypass, and speed/timestamp diagnostic fields on motor status logs.

## Impact

- **New module & unit tests**: `include/motion_controller.h`, `src/motion_controller.cpp`, and `test/test_motion_controller/test_main.cpp` (native Unity tests).
- **Firmware integration**: `src/main.cpp` closed-loop control, safety/OTA/manual reset hooks, and `[Motor]` / `?` serial log formatting.
- **Specs & docs**: Delta spec in `openspec/changes/add-motor-accel-decel/specs/resistance-control/spec.md` (later synced to `openspec/specs/resistance-control/spec.md`) and `docs/pinouts.md` (note `35%–80%` ramped auto PWM range).
- **No breaking changes** to `motor-driver` (`Motor` already exposes dynamic `forward(speedPercent)`, `reverse(speedPercent)`, and `setSpeedPercent(speedPercent)` with redundant-write suppression).
