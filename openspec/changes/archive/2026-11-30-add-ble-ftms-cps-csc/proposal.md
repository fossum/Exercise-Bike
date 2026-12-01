# Proposal

## Why

The ESP32-C6 does not have ANT+ radio hardware, so fitness watches (e.g., Garmin, Coros, Apple Watch) and standard indoor cycling platforms (e.g., Zwift, Garmin Connect IQ apps) cannot connect to the exercise bike over ANT+. Advertising the standard Bluetooth SIG Fitness Machine Service (FTMS `0x1826`), Cycling Power Service (CPS `0x1818`), and Cycling Speed and Cadence Service (CSC `0x1816`) simultaneously on the ESP32-C6 enables native exercise watch telemetry pairing and bidirectional resistance control from Zwift or Connect IQ apps alongside existing Echelon BLE support (GitHub issue #15).

## What Changes

- Add a standard Bluetooth SIG Fitness BLE subsystem (`FitnessBLE` + platform-independent protocol/session/estimator engine) exposing:
  - **FTMS (`0x1826`)**: Fitness Machine Feature (`0x2ACC`), Indoor Bike Data (`0x2AD2`), Supported Resistance Level Range (`0x2AD6`, levels `1..32`), Supported Power Range (`0x2AD8`), Fitness Machine Control Point (`0x2AD9`), and Fitness Machine Status (`0x2ADA`).
  - **CPS (`0x1818`)**: Cycling Power Measurement (`0x2A63`), Cycling Power Feature (`0x2A65`), and Sensor Location (`0x2A5D`).
  - **CSC (`0x1816`)**: CSC Measurement (`0x2A5B`, cumulative crank revolutions and `1/1024 s` last crank event time), CSC Feature (`0x2A5C`), and Sensor Location (`0x2A5D`).
- Support FTMS Control Point (`0x2AD9`) resistance control modes:
  - Request Control (`0x00`), Reset (`0x01`), Start/Resume (`0x07`), Stop/Pause (`0x08`)
  - Set Target Resistance Level (`0x04`) mapped directly to bike levels `1..32`
  - Set Target Power / ERG (`0x05`) dynamically solving/adjusting resistance level `1..32` for the requested wattage at current cadence
  - Set Indoor Bike Simulation Parameters (`0x11`, used by Zwift) mapping road grade/rolling resistance to resistance level `1..32`
- Add a tunable power (W) and speed (km/h) estimator derived from resistance level (`1..32`) and cadence (RPM), reporting `0 W` and `0 km/h` when cadence is `0 RPM`.
- Introduce a shared BLE server and advertising coordinator so Echelon BLE (`0x69f0`/`0x69f1`) and standard Fitness BLE (`0x1826`, `0x1818`, `0x1816`) coexist on a single ESP32-C6 `BLEServer` without exceeding the 31-byte legacy BLE advertising PDU limit, and support multiple concurrent BLE clients (e.g., an exercise watch on CPS/CSC plus Zwift or a tablet on FTMS/Echelon) up to the stack's connection limit.
- Extend `CadenceSensor::Snapshot` to include `lastPulseMs` and `hasPulse` so CSC and CPS emit accurate `1/1024 s` Last Crank Event Time values from the actual reed-switch interrupt timestamp.
- Integrate `FitnessBLE` into `src/main.cpp` so FTMS resistance commands update the shared target resistance level and resume closed-loop motor control just like rotary encoder and Echelon BLE `0xB1` commands.

## Capabilities

### New Capabilities
- `fitness-ble`: Standard Bluetooth SIG FTMS (`0x1826`), CPS (`0x1818`), and CSC (`0x1816`) GATT services, tunable resistance-and-cadence power/speed estimation, and FTMS Control Point (`0x2AD9`) resistance control (Target Resistance Level `0x04`, Target Power / ERG `0x05`, and Indoor Bike Simulation `0x11`).

### Modified Capabilities
- `cadence-sensing`: Expose `lastPulseMs` and `hasPulse` in `CadenceSensor::Snapshot` so BLE CSC and CPS measurements derive exact `1/1024 s` crank event timestamps from ISR pulse times.
- `echelon-ble`: Share the ESP32 `BLEServer`, connection lifecycle callbacks, and advertising payload with `fitness-ble` instead of exclusively owning `BLEDevice` / `BLEServer` / `BLEAdvertising`.
- `resistance-control`: Accept target resistance updates from FTMS Control Point commands (in addition to rotary encoder and Echelon BLE `0xB1`) to update `targetADC` and resume automatic closed-loop control, and supply live resistance and cadence snapshots to both Echelon BLE and Fitness BLE.

## Impact

- **Firmware / Code**:
  - New files: `include/fitness_ble.h`, `src/fitness_ble.cpp`, `include/ble_server_manager.h`, `src/ble_server_manager.cpp` (or shared server coordinator), `test/test_fitness_ble/test_main.cpp`.
  - Modified files: `include/cadence_sensor.h`, `src/cadence_sensor.cpp`, `include/echelon_ble.h`, `src/echelon_ble.cpp`, `src/main.cpp`, `test/test_cadence/test_main.cpp`, `test/test_echelon_ble/test_main.cpp`.
- **Dependencies**: Uses the existing built-in ESP32 Arduino BLE (NimBLE) stack already configured for `esp32-c6-devkitc-1`; no new external PlatformIO library dependencies required.
- **Testing**: Pure C++ protocol encoders, FTMS Control Point state machine, power/speed estimator, and ERG/simulation mappers are unit-testable on `[env:native]` via PlatformIO Unity tests.
