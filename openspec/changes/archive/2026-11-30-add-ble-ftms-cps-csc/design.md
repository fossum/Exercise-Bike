# Design

## Context

See `proposal.md` for motivation and scope.

Current architecture in `Exercise-Bike`:
- Target hardware: `esp32-c6-devkitc-1` (`espressif32` Arduino framework, which compiles the built-in BLE library over NimBLE with `CONFIG_NIMBLE_ENABLED`).
- `src/main.cpp` runs a `10 ms` closed-loop control loop reading `Potentiometer`, `CadenceSensor`, and `RotaryEncoder`, enforcing hard travel limits (`400..1920` raw ADC) before any BLE work, and calling `bikeBle.update(...)`.
- `EchelonBLE` (`include/echelon_ble.h`, `src/echelon_ble.cpp`) currently initializes `BLEDevice`, creates the single `BLEServer`, registers itself as the sole `BLEServerCallbacks`, creates `0x69f0`/`0x69f1`, configures `BLEAdvertising`, and starts advertising.
- `CadenceSensor` (`include/cadence_sensor.h`, `src/cadence_sensor.cpp`) tracks `_revolutions`, `_lastPulseMs`, `_instantRpm`, and `_hasPulse` under a spinlock, and returns `Snapshot { rpm, revolutions }`.
- Native unit tests run on `[env:native]` (`-std=c++17`) without Arduino headers, using platform-independent logic classes (`EchelonSession`, `EchelonProtocol`, `EchelonRxQueue`).

## Goals / Non-Goals

**Goals:**
- Coexist FTMS (`0x1826`), CPS (`0x1818`), CSC (`0x1816`), and Echelon (`0x69f0`/`0x69f1`) on a single ESP32-C6 `BLEServer` with zero external library additions.
- Fit all advertised service UUIDs and FTMS Service Data + Local Name cleanly inside the 31-byte legacy Advertising PDU and 31-byte Scan Response PDU.
- Allow concurrent BLE connections (e.g., exercise watch on CPS/CSC + Zwift or tablet on FTMS/Echelon) by fan-out dispatching `BLEServerCallbacks` and restarting advertising while connection slots remain.
- Keep BLE host callbacks (`onConnect`, `onDisconnect`, `onSubscribe`, `onWrite`) non-blocking and spinlock-synchronized with `loopTask`, matching the `EchelonBLE` pattern.
- Keep all Bluetooth SIG packet encoders, FTMS Control Point state machine, power/speed estimator, and ERG/simulation solvers platform-independent and fully unit-tested on `[env:native]`.

**Non-Goals:**
- Adding external ANT+ hardware transceivers (ESP32-C6 lacks ANT+ radio).
- Calibrating the power curve against a physical strain-gauge power meter in hardware (the curve parameters are structured as tunable constants so the owner can calibrate later).
- Implementing BLE bonding/pairing or encrypted GATT characteristics (fitness watches and Zwift expect open/unencrypted FTMS, CPS, and CSC characteristics).
- Implementing CSC wheel revolution data (stationary indoor bike only has a crank reed switch, so CSC exposes Crank Revolution Data only).

## Decisions

### 1. Shared BLE Server Coordinator (`BleServerManager`)
- **Decision**: Introduce a lightweight `BleServerManager` (`include/ble_server_manager.h`, `src/ble_server_manager.cpp`) that owns `BLEDevice::init(deviceName)`, `BLEServer*`, `BLEServerCallbacks`, connection count tracking, and `BLEAdvertising` setup. Both `EchelonBLE` and `FitnessBLE` register their GATT services on the shared `BLEServer*` via `begin(BleServerManager&)` (with `EchelonBLE::begin()` retained or adapted cleanly) and receive `onConnect(connId)` / `onDisconnect(connId)` notifications via registered listeners.
- **Multi-client advertising**: In `onConnect`, if `connectedCount < maxConnections` (querying `CONFIG_BT_NIMBLE_MAX_CONNECTIONS`, defaulting to `3` on NimBLE or `1` on Bluedroid), `BleServerManager` flags/restarts advertising so a second device (e.g., Garmin watch + Zwift) can connect concurrently. In `onDisconnect`, advertising restarts automatically.
- **Per-client Echelon / FTMS isolation**: `EchelonBLE` tracks connection count / Echelon characteristic subscriptions (`0x69f3`/`0x69f4`) rather than resetting an active Echelon session when an unrelated watch disconnects; similarly, `FitnessBLE` tracks FTMS/CPS/CSC subscriptions and releases FTMS control only when the controlling connection disconnects (or when all clients disconnect).
- **Alternative considered**: Embedding FTMS/CPS/CSC directly inside `EchelonBLE`. Rejected because `src/echelon_ble.cpp` is already 965 lines and mixing proprietary Echelon framing with Bluetooth SIG services hurts maintainability and testability.

### 2. Legacy 31-Byte Advertising & Scan Response PDU Budget
- **Decision**: Explicitly construct `BLEAdvertisementData` for both the primary Advertising PDU and Scan Response PDU so the byte budgets are deterministic and guaranteed `<= 31` bytes:
  - **Primary Advertising PDU (29 bytes <= 31 bytes)**:
    - Flags AD (`0x01`): `3 bytes` (`LE General Discoverable | BR/EDR Not Supported`)
    - Complete List of 128-bit Service UUIDs (`0x07`): `18 bytes` (`0bf669f0-45f2-11e7-9598-0800200c9a66` for Echelon discovery)
    - Complete List of 16-bit Service UUIDs (`0x03`): `8 bytes` (`0x1826` FTMS, `0x1818` CPS, `0x1816` CSC — `1 len + 1 type + 3*2 bytes`)
    - Total = `3 + 18 + 8 = 29 bytes`.
  - **Scan Response PDU (24 bytes <= 31 bytes)**:
    - Complete Local Name (`0x09`): `2 + 15 = 17 bytes` (`"ECHEX-5s-109843"`)
    - FTMS Service Data 16-bit (`0x16`): `7 bytes` (`len=6, type=0x16, uuid=0x26,0x18, flags=0x01 (available), machine_type=0x20,0x00 (Indoor Bike)`)
    - Total = `17 + 7 = 24 bytes`.
- **Rationale**: Putting all four service UUIDs in the primary PDU ensures passive scanners (Garmin watches, Apple Watch, Zwift, Echelon tablet) immediately see the services on the first advertisement, while active scanners receive the local name and FTMS Indoor Bike service data in the scan response.
- **Alternative considered**: Using `BLEAdvertising::addServiceUUID()` repeatedly without explicit `BLEAdvertisementData`. Rejected because Arduino-ESP32's default packing can silently truncate or drop UUIDs when combining a 128-bit UUID, three 16-bit UUIDs, and a 15-character name.

### 3. Platform-Independent `FitnessProtocol` & `FitnessSession` Architecture
- **Decision**: Mirror `EchelonProtocol` / `EchelonRxQueue` / `EchelonSession` / `EchelonBLE` with:
  - `FitnessEstimator`: pure C++ power (W) and speed (km/h) estimator + inverse ERG solver and Zwift simulation grade mapper.
  - `FitnessProtocol`: pure C++ little-endian encoders/decoders for FTMS (`0x2ACC`, `0x2AD6`, `0x2AD8`, `0x2AD2`, `0x2AD9`, `0x2ADA`), CPS (`0x2A65`, `0x2A63`, `0x2A5D`), and CSC (`0x2A5C`, `0x2A5B`, `0x2A5D`).
  - `FitnessControlQueue`: fixed-size ring buffer (capacity 16, max frame 32 B) for non-blocking `0x2AD9` Control Point writes from NimBLE callbacks to `loopTask`.
  - `FitnessSession`: owns FTMS control ownership (`hasControl`, `controlMode` = Manual/Level, ERG, Simulation), `1 Hz` drift-free telemetry tick, ERG re-evaluation on cadence changes, and Control Point command handling.
  - `FitnessBLE`: ESP32 Arduino/NimBLE GATT adapter wrapping `FitnessSession` and registering services on `BleServerManager`.
- **Rationale**: Allows 100% of Bluetooth SIG binary encoding, Control Point state transitions, ERG math, and simulation mapping to be verified on `[env:native]` with Unity unit tests.

### 4. Tunable Power & Speed Estimation Curve + ERG / Simulation Mapping
- **Decision**: Use a configurable `PowerCurveConfig` struct with sensible indoor magnetic-bike defaults (monotonic in both resistance level `L ∈ [1..32]` and cadence `RPM`):
  - **Power (W)**: When `rpm == 0`, `powerW = 0`. Otherwise:
    - Normalized resistance `r = (L - 1) / 31.0f` (`0.0 .. 1.0`).
    - Magnetic eddy-current brake torque scales roughly linearly with resistance setting and cadence, so `powerW = round(rpm * (c0 + c1 * r + c2 * r^2) + c3 * rpm^2 * r)` (tuned so e.g. `L=1, 80 RPM ≈ 45 W`, `L=16, 80 RPM ≈ 160 W`, `L=32, 90 RPM ≈ 450 W`, capped to `[0, kMaxPowerW]` where `kMaxPowerW = 1000 W`).
  - **Virtual Speed (km/h)**: When `rpm == 0`, `speedKmh = 0.0f`. Otherwise derived from estimated power via a standard flat-road cycling speed approximation (or monotonic power-to-speed mapping, e.g., `speedKmh = kSpeedCoeff * cbrt(powerW)` with sensible floor/cap, giving `~25 km/h` at `120 W` and `~36 km/h` at `300 W`).
  - **ERG Solver (`Set Target Power 0x05`)**: Given `targetPowerW` and current `rpm > 0`, evaluate `estimatePowerW(L, rpm)` across `L = 1..32` (only 32 integer candidates — exact, monotonic, zero numerical instability!) and pick the `L` minimizing `|estimatePowerW(L, rpm) - targetPowerW|`. To avoid motor hunting from minor 1–2 RPM cadence jitter in ERG mode, apply a small hysteresis threshold (e.g., only emit a new level when the optimal level differs from current and the power error exceeds a deadband, or rate-limit ERG adjustments to once per `1000 ms`). When `rpm == 0`, hold the current resistance level.
  - **Simulation Mapper (`Set Indoor Bike Simulation 0x11`)**: Parse `windSpeed` (`sint16`, `0.001 m/s`), `grade` (`sint16`, `0.01%`), `crr` (`uint8`, `0.0001`), and `cw` (`uint8`, `0.01 kg/m`). Map `gradePercent = grade * 0.01f` linearly from `[-5.0%, +15.0%]` (configurable) onto `[1..32]` with a base flat-road level (e.g., `0%` grade -> level `8`, `+15%` -> level `32`, `-5%` -> level `1`), adding a small optional wind/crr offset clamped to `1..32`.
- **Rationale**: Exhaustive 32-level search for ERG is `O(32)`, exact, and guaranteed to stay synchronized with `estimatePowerW` even if the owner later replaces the curve with a measured lookup table.

### 5. Bluetooth SIG Characteristic Encoding Details
- **FTMS (`0x1826`)**:
  - `0x2ACC` Fitness Machine Feature (8 bytes, Read):
    - Machine Features (uint32 LE): `bit 1` (Cadence) | `bit 7` (Resistance Level) | `bit 14` (Power Measurement) = `0x00004082`.
    - Target Setting Features (uint32 LE): `bit 2` (Resistance Target) | `bit 3` (Power Target) | `bit 13` (Indoor Bike Simulation) = `0x0000200C`.
  - `0x2AD6` Supported Resistance Level Range (6 bytes, Read): `min = 10` (`1.0` in `0.1` units) or `min = 1, max = 32, inc = 1`?
    - **Resolution note**: Per FTMS v1.0, `0x2AD6` fields (`Min`, `Max`, `Min Increment`) are `sint16` / `uint16` with resolution `0.1` (M=1, d=-1, b=0), and `Set Target Resistance Level (0x04)` parameter is `sint16` (or `uint8` in some older drafts; FTMS v1.0 Table 4.16 specifies `sint16` in `0.1` resolution, though some apps send 1-byte `uint8`!).
    - **Decision**: Declare `0x2AD6` as `min = 10` (`1.0`), `max = 320` (`32.0`), `inc = 10` (`1.0`). In `0x04` handler: accept both 2-byte `sint16` (dividing by 10 with rounding, clamped to `1..32`) and 1-byte `uint8` fallback (treating as direct `1..32` if 1 byte payload is received) for maximum interoperability with Zwift and Connect IQ apps. In `0x2AD2` Indoor Bike Data, Resistance Level (`sint16`, unitless resolution 1) encodes `level` (`1..32`).
  - `0x2AD8` Supported Power Range (6 bytes, Read): `min = 0 W`, `max = 1000 W`, `inc = 1 W`.
  - `0x2AD2` Indoor Bike Data (Notify, 10 bytes):
    - Flags (`uint16` LE): `0x0064` = `bit 0 = 0` (More Data=0 -> Instantaneous Speed present), `bit 2 = 1` (Instantaneous Cadence present), `bit 5 = 1` (Resistance Level present), `bit 6 = 1` (Instantaneous Power present).
    - Instantaneous Speed (`uint16` LE, `0.01 km/h`)
    - Instantaneous Cadence (`uint16` LE, `0.5 RPM`, i.e., `rpm * 2`)
    - Resistance Level (`sint16` LE, `1..32`)
    - Instantaneous Power (`sint16` LE, watts)
  - `0x2AD9` Fitness Machine Control Point (Write + Indicate):
    - Response indication format: `[0x80, reqOpcode, resultCode]`.
  - `0x2ADA` Fitness Machine Status (Notify):
    - Emits `0x01` (Reset), `0x02` (Stopped/Paused), `0x04` (Started/Resumed), `0x07` (Target Resistance Level Changed + `sint16` value), `0x08` (Target Power Changed + `sint16` watts), `0x12` (Indoor Bike Simulation Parameters Changed).
- **CPS (`0x1818`)**:
  - `0x2A65` Cycling Power Feature (4 bytes, Read): `0x00000008` (`bit 3` = Crank Revolution Data Supported).
  - `0x2A5D` Sensor Location (1 byte, Read): `0x05` (Left Crank) or `0x0D` (Rear Hub).
  - `0x2A63` Cycling Power Measurement (8 bytes, Notify):
    - Flags (`uint16` LE): `0x0020` (`bit 5` = Crank Revolution Data Present).
    - Instantaneous Power (`sint16` LE, watts).
    - Cumulative Crank Revolutions (`uint16` LE, `revolutions & 0xFFFF`).
    - Last Crank Event Time (`uint16` LE, `1/1024 s` ticks: `(lastPulseMs * 1024ULL / 1000ULL) & 0xFFFF`).
- **CSC (`0x1816`)**:
  - `0x2A5C` CSC Feature (2 bytes, Read): `0x0002` (`bit 1` = Crank Revolution Data Supported).
  - `0x2A5D` Sensor Location (1 byte, Read): `0x05` (Left Crank).
  - `0x2A5B` CSC Measurement (5 bytes, Notify):
    - Flags (`uint8`): `0x02` (`bit 1` = Crank Revolution Data Present).
    - Cumulative Crank Revolutions (`uint16` LE, `revolutions & 0xFFFF`).
    - Last Crank Event Time (`uint16` LE, `1/1024 s` ticks).

### 6. Extending `CadenceSensor::Snapshot`
- **Decision**: Add `uint32_t lastPulseMs = 0;` and `bool hasPulse = false;` fields to `CadenceSensor::Snapshot` (after `rpm` and `revolutions`, with default initializers so existing aggregate initializations remain valid). In `snapshotUnlocked()`, preserve `_lastPulseMs` even when `_hasPulse` latches `false` after `stopTimeoutMs`, so CSC and CPS keep reporting the exact last crank event time while stationary (preventing phantom RPM spikes on watches).

### 7. Control Precedence in `src/main.cpp`
- **Decision**: Both `EchelonBLE` and `FitnessBLE` register `onTargetResistanceChanged` callbacks that call `encoder.setLevel(newLevel)`. Turning the physical rotary encoder or receiving an Echelon `0xB1` command also notifies `FitnessBLE` to exit ERG/Simulation mode (reverting to Manual/Level mode) so ERG does not fight the user's manual knob adjustment!

## Risks / Trade-offs

- **[Risk] BLE Advertising PDU overflow on ESP32-C6** → Mitigation: Manually assemble primary (`29 B`) and scan-response (`24 B`) `BLEAdvertisementData` payloads and add a native unit test asserting payload byte lengths `<= 31 B`.
- **[Risk] Simultaneous Echelon + Fitness BLE GATT table RAM / attribute handle count** → Mitigation: Keep characteristics minimal and spec-compliant (no unnecessary optional descriptors on NimBLE, where CCCD is auto-managed); verify flash/RAM usage with `pio run -e esp32-c6-devkitc-1`.
- **[Risk] ERG mode motor hunting from 1–2 RPM cadence fluctuations** → Mitigation: Rate-limit ERG level adjustments (`>= 1000 ms` interval) and require a minimum wattage-error improvement before stepping the motor; hold level when cadence is `0 RPM`.
- **[Risk] Physical knob vs. FTMS ERG conflict** → Mitigation: Whenever the rotary encoder or Echelon `0xB1` changes the level, cancel active FTMS ERG/Simulation mode so the user's physical input always wins immediately.
- **[Risk] Multi-client disconnect resetting active Echelon or FTMS session** → Mitigation: Track per-connection handles / active connection count in `BleServerManager` and track FTMS control owner `connId`, only resetting Echelon session when Echelon client disconnects and only releasing FTMS control when the controlling client disconnects.
