# Design

## Context

Automatic closed-loop positioning in `src/main.cpp` runs on a `10 ms` tick, sampling a 16x-averaged 12-bit potentiometer (`MIN_SAFE_ADC = 400`, `MAX_SAFE_ADC = 1920`, ~49 ADC counts per resistance level) and driving an H-bridge via `Motor` (`AIN1`, `AIN2`, 8-bit `PWM`, and active-high `STBY`). See `proposal.md` for observed overshoot and chatter telemetry.

Key hardware/software constraints:
- `Motor` (`include/motor.h`, `src/motor.cpp`) already supports dynamic speed changes via `forward(speedPercent)`, `reverse(speedPercent)`, and `setSpeedPercent(speedPercent)`, and skips redundant pin/PWM writes when direction and clamped speed are unchanged.
- `Motor::stop()` puts the H-bridge into coasting standby (`AIN1=LOW, AIN2=LOW, PWM=0, STBY=LOW`), which is required by `openspec/specs/motor-driver/spec.md`.
- Hard safety cutoffs (`MIN_SAFE_ADC` / `MAX_SAFE_ADC`) and the wrong-direction/stall safety watchdog in `src/main.cpp` must remain authoritative and uncompromised.

## Goals / Non-Goals

**Goals:**
- Smoothly accelerate PWM speed from a breakaway floor up to cruising speed to eliminate mechanical start jolts and reduce initial motor-on current/ADC sag.
- Smoothly decelerate as the carriage approaches `targetADC` so coasting overshoot upon `Motor::stop()` stays small enough not to trigger reverse hunting.
- Eliminate post-stop `s -> r` / `r -> s` chatter using asymmetric start/stop deadbands and a short post-stop settle cooldown.
- Keep direction reversals safe by briefly pausing at `Stopped` before ramping up in the opposite direction.
- Isolate the motion-profile state machine in pure, host-testable C++ (`MotionController`) verified under `pio test -e native`.

**Non-Goals:**
- Implementing closed-loop PID with integral/derivative windup or changing `Motor::stop()` from standby-coast to active H-bridge braking.
- Applying acceleration or deceleration ramps to manual `'f'`/`'r'`/`'s'` serial commands, hard end-stop cutoffs, OTA lockdown, or safety watchdog stops.
- Adding runtime BLE characteristics for tuning motion parameters.

## Decisions

### 1. Pure C++ `MotionController` decoupled from Arduino/hardware
- **Decision:** Implement `MotionConfig`, `MotionOutput`, and `MotionController` in `include/motion_controller.h` and `src/motion_controller.cpp` taking explicit `(int adc, int targetAdc, uint32_t dtMs)` inputs and returning `{MotorDirection direction, float speedPercent}`.
- **Rationale:** Matches the existing host-testable architecture used by `FitnessSession`, `EchelonSession`, `OtaSession`, and `Motor`, enabling deterministic unit tests for every millisecond ramp, reversal, hysteresis, and cooldown edge case under `pio test -e native`.
- **Alternatives considered:** Inline ramp variables inside `src/main.cpp` (rejected: untestable on `native`, clutters `loop()`, mixes safety cutoffs with ramp math).

### 2. Trapezoidal velocity profile with distance-bounded deceleration and rate limiting
- **Decision:** Combine a time-based acceleration cap, a linear distance-based deceleration envelope, and a time-based deceleration rate limit using default `MotionConfig`:
  - `minSpeedPercent = 35.0f` (breakaway floor under magnetic eddy-current drag)
  - `maxSpeedPercent = 80.0f` (existing cruise speed ceiling)
  - `accelDurationMs = 250` (`0.18 %/ms` ramp up, ~`1.8%` per `10 ms` loop)
  - `decelDurationMs = 150` (`0.30 %/ms` ramp down, ~`3.0%` per `10 ms` loop)
  - `decelWindowAdc = 120` (~2.4 resistance levels; linearly interpolates from `maxSpeedPercent` at `>= 120` counts down to `minSpeedPercent` at `stopDeadbandAdc`)
  - `minSafeAdc = 400`, `maxSafeAdc = 1920` (controller never commands `Forward` when `adc >= maxSafeAdc` or `Reverse` when `adc <= minSafeAdc`)
- **Step evaluation while running:**
  1. Compute `error = targetAdc - adc` and `dist = abs(error)`.
  2. Compute `distanceCap`:
     - If `dist >= decelWindowAdc`: `maxSpeedPercent`.
     - Else if `dist <= stopDeadbandAdc`: `minSpeedPercent`.
     - Else: linear interpolation `minSpeedPercent + (maxSpeedPercent - minSpeedPercent) * (dist - stopDeadbandAdc) / (decelWindowAdc - stopDeadbandAdc)`.
  3. Compute `accelAllowed = currentSpeed + (maxSpeedPercent - minSpeedPercent) * (dtMs / accelDurationMs)` (clamping `dtMs` to `[0, 100]` ms so loop jitter cannot produce wild steps).
  4. Compute `decelFloor = currentSpeed - (maxSpeedPercent - minSpeedPercent) * (dtMs / decelDurationMs)`.
  5. Desired speed = `clamp(distanceCap, max(minSpeedPercent, decelFloor), min(maxSpeedPercent, accelAllowed))`.
- **Rationale:** A pure time-based deceleration would not adapt to varying travel distances (1 level vs. 20 levels), whereas a pure distance-based taper without rate limiting could drop speed abruptly on a sudden target jump; combining `min(distanceCap, accelAllowed)` bounded below by `max(minSpeedPercent, decelFloor)` handles both single-level nudges and multi-level jumps smoothly.
- **Alternatives considered:** Full PID velocity/position loop (rejected: unnecessary tuning complexity for an open-loop brushed DC carriage whose static friction varies across resistance levels; derivative kick on potentiometer ADC noise causes audible PWM buzz).

### 3. Asymmetric deadband hysteresis, post-stop settle cooldown, and target-change bypass
- **Decision:**
  - Use `startDeadbandAdc = 30` (safely below 1 resistance level ≈ `49` ADC counts) and `stopDeadbandAdc = 15`.
  - When transitioning from `Running` to `Stopped` upon entering `|error| <= stopDeadbandAdc`, enter `Settling` for `settleMs = 150 ms`.
  - Call `motionController.onTargetChanged()` whenever `encoder.hasChanged()` updates `targetADC` in `src/main.cpp`, which clears any remaining `Settling` timer so rapid user dial turns or BLE commands respond immediately.
- **Rationale:** Observed logs show `Pot ADC` settles/jumps up to ~25–50 counts immediately after `Motor::stop()` due to coasting and rail recovery. Using `30` to start (`< 49` per level) and `15` to stop prevents re-triggering on stationary targets, while the `150 ms` settle window suppresses immediate 10 ms electrical-sag chatter without penalizing intentional level changes.

### 4. Zero-crossing pause on direction reversals
- **Decision:** When `Running` in one direction (`Forward` or `Reverse`) and `error` crosses past the opposite `startDeadbandAdc` (e.g., `error < -30` while moving `Forward`), transition to `ReversingPause` (`Stopped`, `0%` PWM) for `reversalPauseMs = 50 ms`, then start in the new direction at `minSpeedPercent` (`35%`).
- **Rationale:** Gives the DC motor and mechanical gear train 50 ms to shed inertia and prevents reversing straight from high duty into the opposite polarity; `Motor::applyOutput()` also guarantees break-before-make pin ordering (`LOW` before `HIGH`).

### 5. Safety watchdog and hard-limit integration in `src/main.cpp`
- **Decision:**
  - Call `motionController.reset()` whenever: (a) a hard safe limit (`MIN_SAFE_ADC` / `MAX_SAFE_ADC`) stops the motor, (b) OTA mode starts or exits, (c) manual serial override (`'f'`, `'r'`, `'s'`) is entered, or (d) the wrong-direction / stall safety watchdog latches a fault.
  - Keep `MOTOR_STALL_TIMEOUT_MS = 2500 ms` and `MOTOR_WRONG_DIR_GRACE_MS = 400 ms`. At `35%` minimum speed, if the carriage stalls near target under high magnet load, 2500 ms still allows sufficient travel or triggers cleanly if physically jammed; `MotionController` only affects `autoControlEnabled`, leaving `Motor::setModeChar` manual testing untouched.
  - Note on 8-bit PWM quantization: `35%` -> `PWM 89/255`, `80%` -> `PWM 204/255`, with ~4–5 PWM counts per 10 ms tick during acceleration.

## Risks / Trade-offs

- **Breakaway stall at high resistance levels:** `minSpeedPercent = 35%` might not overcome static friction near Level 32 on some bikes → *Mitigation:* `minSpeedPercent` is isolated in `MotionConfig` and logged on `[Motor]` lines; if the carriage stalls during testing, raising `minSpeedPercent` (e.g. `40%`–`45%`) requires changing a single constant without touching control logic.
- **Remaining overshoot at short 1-level steps:** A 1-level step (`~49` ADC counts) starts at `35%` and decelerates inside `120` counts, keeping peak speed low (~`48%` max at 49 counts) → *Mitigation:* Verify via serial `[Motor]` timestamps + `Pot ADC` logs on the bike and tune `decelWindowAdc` (`120`) or `minSpeedPercent` (`35%`) if needed.
- **Loop timing spikes (`dtMs`):** If BLE or logging introduces a brief >10 ms delay, an unclamped `dtMs` could jump the ramp → *Mitigation:* Clamp `dtMs` inside `MotionController::update()` (e.g., `<= 100 ms`).
