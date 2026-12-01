# Tasks

## 1. Cadence Snapshot Extension

- [x] 1.1 Extend `CadenceSensor::Snapshot` in `include/cadence_sensor.h` and `src/cadence_sensor.cpp` to include `uint32_t lastPulseMs = 0` and `bool hasPulse = false`, preserving `lastPulseMs` across stop-timeout expiration; verify existing and new unit tests pass via `pio test -e native -f test_cadence`.
- [x] 1.2 Add unit tests in `test/test_cadence/test_main.cpp` covering `lastPulseMs` and `hasPulse` before first pulse, after pulses, across stop-timeout expiration, and under sub-second ISR clock skew; verify via `pio test -e native -f test_cadence`.

## 2. Shared BLE Server & Advertising Coordinator

- [x] 2.1 Implement `BleServerManager` (`include/ble_server_manager.h`, `src/ble_server_manager.cpp`) owning `BLEDevice::init`, `BLEServer*`, fan-out `onConnect`/`onDisconnect` callbacks, multi-client advertising restart while connection slots remain, and explicit 31-byte-bounded primary (`0x69f0`, `0x1826`, `0x1818`, `0x1816`) and scan-response (local name + FTMS Indoor Bike service data `0x16`) PDU builders; verify PDU builder byte lengths `<= 31` in native unit tests.
- [x] 2.2 Refactor `EchelonBLE` (`include/echelon_ble.h`, `src/echelon_ble.cpp`) to attach its `0x69f0`/`0x69f1` services onto `BleServerManager` instead of exclusively owning `BLEDevice`/`BLEServer`/`BLEAdvertising`, isolating Echelon session resets from unrelated client disconnects; verify via `pio test -e native -f test_echelon_ble` and `pio run -e esp32-c6-devkitc-1`.

## 3. Fitness BLE Protocol, Estimator, and Session Engine

- [x] 3.1 Implement `FitnessEstimator` in `include/fitness_ble.h` and `src/fitness_ble.cpp` with configurable `PowerCurveConfig`, monotonic power (W) and virtual speed (km/h) estimation (`0 W` / `0.00 km/h` at `0 RPM`), 32-level ERG inverse solver with hysteresis/rate limiting, and Zwift Indoor Bike Simulation (`0x11`) grade-to-level mapper; verify via native unit tests in `test/test_fitness_ble/test_main.cpp`.
- [x] 3.2 Implement `FitnessProtocol` little-endian encoders/decoders for FTMS (`0x2ACC`, `0x2AD6`, `0x2AD8`, `0x2AD2`, `0x2AD9` response, `0x2ADA` status), CPS (`0x2A65`, `0x2A63`, `0x2A5D`), and CSC (`0x2A5C`, `0x2A5B`, `0x2A5D`), including `1/1024 s` crank event time conversion and `uint16` wraparound; verify every byte field via `pio test -e native -f test_fitness_ble`.
- [x] 3.3 Implement `FitnessControlQueue` (non-blocking ring buffer) and `FitnessSession` (control ownership, `0x00`/`0x01`/`0x04`/`0x05`/`0x07`/`0x08`/`0x11` Control Point handling, `0x2ADA` status notifications, `1 Hz` drift-free FTMS/CPS/CSC telemetry ticks, and manual-override cancellation of ERG/Simulation mode); verify all control modes, error codes (`0x02`/`0x03`/`0x05`), and subscription gating via `pio test -e native -f test_fitness_ble`.

## 4. ESP32-C6 GATT Adapter & Main Control Loop Integration

- [x] 4.1 Implement the Arduino/NimBLE `FitnessBLE` GATT adapter in `src/fitness_ble.cpp` registering FTMS (`0x1826`), CPS (`0x1818`), and CSC (`0x1816`) services on `BleServerManager` with spinlock-synchronized `onWrite`/`onSubscribe`/`onConnect`/`onDisconnect` callbacks and `loopTask`-only telemetry/indication dispatch; verify clean compilation via `pio run -e esp32-c6-devkitc-1`.
- [x] 4.2 Integrate `BleServerManager` and `FitnessBLE` in `src/main.cpp` alongside `EchelonBLE`, routing FTMS target resistance callbacks to `encoder.setLevel(newLevel)`, cancelling active FTMS ERG/Simulation mode on physical rotary encoder or Echelon `0xB1` changes, and feeding the live resistance level and atomic `CadenceSensor::Snapshot` to both BLE subsystems; verify clean firmware build via `pio run -e esp32-c6-devkitc-1`.

## 5. End-to-End Verification

- [x] 5.1 Run the full native test suite (`pio test -e native`) and ESP32-C6 firmware build (`pio run -e esp32-c6-devkitc-1`) and verify zero warnings/errors and all tests passing.
- [x] 5.2 Verify on ESP32-C6 hardware (or BLE scanner such as nRF Connect / Garmin watch / Zwift) that `0x1826` (FTMS), `0x1818` (CPS), `0x1816` (CSC), and `0x69f0` (Echelon) advertise simultaneously, live cadence/power/resistance notifications stream at `1 Hz`, and FTMS Control Point commands (`0x04`, `0x05`, `0x11`) drive the resistance motor within `400..1920` ADC safe limits.

## Workflow follow-up

- Archive the change after implementation and review requirements are satisfied (`openspec archive add-ble-ftms-cps-csc`).
- Verify the archived specs and delta merge result.
