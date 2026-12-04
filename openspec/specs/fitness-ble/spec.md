# fitness-ble Specification

## Purpose

Exposes standard Bluetooth SIG Fitness Machine Service (FTMS `0x1826`), Cycling Power Service (CPS `0x1818`), and Cycling Speed and Cadence Service (CSC `0x1816`) GATT peripherals with tunable power and speed estimation and bidirectional FTMS Control Point resistance control so fitness watches, Zwift, and Connect IQ apps can read telemetry and control bike resistance.

## Requirements

### Requirement: Simultaneous BLE advertising of FTMS, CPS, CSC, and Echelon services
The fitness BLE subsystem SHALL register FTMS (`0x1826`), CPS (`0x1818`), and CSC (`0x1816`) GATT services alongside the Echelon service on the shared BLE server, advertise all three 16-bit fitness service UUIDs together with the Echelon discovery UUID within the 31-byte legacy BLE advertising PDU, include the FTMS Service Data AD structure (available, Indoor Bike type `0x0020`) and device local name in the scan response PDU, and continue advertising while additional client connection slots remain available.

#### Scenario: Discovering FTMS, CPS, CSC, and Echelon simultaneously
- **WHEN** a fitness watch or cycling app scans for BLE peripherals advertising `0x1826`, `0x1818`, `0x1816`, or `0x69f0`
- **THEN** the ESP32-C6 advertising and scan-response packets expose all four service UUIDs, FTMS Indoor Bike service data, and the device name without exceeding 31 bytes per PDU

#### Scenario: Concurrent multi-client connections
- **WHEN** a first BLE client (such as an exercise watch) connects while additional connection slots remain available on the BLE stack
- **THEN** advertising automatically resumes so a second client (such as Zwift or a tablet) can discover and connect concurrently

### Requirement: Tunable power and speed estimation from resistance and cadence
The fitness BLE subsystem SHALL estimate instantaneous power (in watts) and virtual speed (in km/h) from the current resistance level (`1..32`) and crank cadence (`RPM`) using a monotonic, configurable estimation curve, returning `0 W` and `0.00 km/h` whenever cadence is `0 RPM` and clamping estimated power to the declared Supported Power Range.

#### Scenario: Zero cadence produces zero power and zero speed
- **WHEN** cadence is `0 RPM` at any resistance level in `1..32`
- **THEN** estimated instantaneous power is `0 W` and estimated speed is `0.00 km/h`

#### Scenario: Monotonic power and speed increase with cadence and resistance
- **WHEN** cadence increases at a fixed resistance level, or resistance level increases at a fixed non-zero cadence
- **THEN** estimated instantaneous power increases monotonically and remains within the declared Supported Power Range

### Requirement: FTMS GATT telemetry and capability characteristics
The fitness BLE subsystem SHALL expose FTMS (`0x1826`) characteristics for Fitness Machine Feature (`0x2ACC`, Read — declaring Cadence, Resistance Level, Power Measurement, Resistance Target Setting, Power Target Setting, and Indoor Bike Simulation), Supported Resistance Level Range (`0x2AD6`, Read — `1..32` with increment `1`), Supported Power Range (`0x2AD8`, Read), Indoor Bike Data (`0x2AD2`, Notify — reporting Instantaneous Speed in `0.01 km/h`, Instantaneous Cadence in `0.5 RPM`, Resistance Level, and Instantaneous Power in `W`), Fitness Machine Control Point (`0x2AD9`, Write + Indicate), and Fitness Machine Status (`0x2ADA`, Notify), streaming `0x2AD2` notifications at `1 Hz` when subscribed.

#### Scenario: Encoding Indoor Bike Data packet
- **WHEN** the bike is at resistance level `16`, cadence `80 RPM`, estimated power `180 W`, and estimated speed `28.50 km/h`
- **THEN** the `0x2AD2` Indoor Bike Data payload sets the flags for Instantaneous Cadence, Resistance Level, and Instantaneous Power (with Instantaneous Speed present by default when bit 0 is `0`) and encodes speed as `2850` (`0.01 km/h`), cadence as `160` (`0.5 RPM`), resistance as `16`, and power as `180` in little-endian format

#### Scenario: Gating notifications on client subscription
- **WHEN** no client is subscribed to `0x2AD2`
- **THEN** the subsystem does not transmit `0x2AD2` notifications until a client enables notifications via CCCD

### Requirement: FTMS Control Point resistance control modes
The fitness BLE subsystem SHALL process FTMS Control Point (`0x2AD9`) writes on the main loop via a non-blocking RX queue, reply to every write with a Control Point Response Code indication (`0x80`, request opcode, result code), require Request Control (`0x00`) before accepting mutating control opcodes (returning `Control Not Permitted` `0x05` otherwise), emit Fitness Machine Status (`0x2ADA`) notifications on state/target changes, and support:
- `Request Control (0x00)` and `Reset (0x01)`
- `Start or Resume (0x07)` and `Stop or Pause (0x08)`
- `Set Target Resistance Level (0x04)`: map the incoming signed `0.1`-resolution resistance value to bike level `1..32` (clamped), exit ERG/simulation overrides, and invoke the target-resistance callback
- `Set Target Power (0x05)` (ERG mode): store the requested target power (clamped to Supported Power Range), dynamically solve and update bike resistance level `1..32` from the inverse power curve as cadence changes (holding current level when cadence is `0 RPM`), and invoke the target-resistance callback when the solved level changes
- `Set Indoor Bike Simulation Parameters (0x11)`: parse wind speed, grade (`0.01%`), rolling resistance (`crr`), and wind resistance (`cw`), map simulated grade/load to bike resistance level `1..32`, and invoke the target-resistance callback

#### Scenario: Rejecting target command before Request Control
- **WHEN** a client writes `Set Target Resistance Level (0x04)` before sending `Request Control (0x00)`
- **THEN** the controller responds on `0x2AD9` with `[0x80, 0x04, 0x05]` (`Control Not Permitted`) and does not alter target resistance

#### Scenario: Setting target resistance level via FTMS
- **WHEN** a client with control writes `Set Target Resistance Level (0x04)` for level `20`
- **THEN** the controller invokes the target-resistance callback with `20`, indicates `[0x80, 0x04, 0x01]` (`Success`) on `0x2AD9`, and notifies `Target Resistance Level Changed (0x07)` on `0x2ADA`

#### Scenario: Dynamic resistance adjustment in ERG mode
- **WHEN** a client with control writes `Set Target Power (0x05)` for `200 W` and the rider's cadence subsequently drops from `90 RPM` to `70 RPM`
- **THEN** the controller recomputes the resistance level required to produce approximately `200 W` at `70 RPM`, raises the target resistance level within `1..32`, and invokes the target-resistance callback

#### Scenario: Mapping Zwift simulation grade to resistance level
- **WHEN** a client with control writes `Set Indoor Bike Simulation Parameters (0x11)` with a steeper positive grade (e.g., `+6.00%` vs `0.00%`)
- **THEN** the controller maps the higher grade to a correspondingly higher resistance level in `1..32`, invokes the target-resistance callback, and indicates `[0x80, 0x11, 0x01]` (`Success`) on `0x2AD9`

#### Scenario: Rejecting unsupported or malformed Control Point opcodes
- **WHEN** a client writes an unsupported opcode or a truncated payload for a known opcode
- **THEN** the controller indicates `[0x80, opcode, 0x02]` (`Op Code Not Supported`) or `[0x80, opcode, 0x03]` (`Invalid Parameter`) without modifying resistance state

### Requirement: Cycling Power Service (CPS) telemetry
The fitness BLE subsystem SHALL expose CPS (`0x1818`) with Cycling Power Feature (`0x2A65`, Read — declaring Crank Revolution Data Supported), Sensor Location (`0x2A5D`, Read — Rear Wheel or Crank), and Cycling Power Measurement (`0x2A63`, Notify at `1 Hz` when subscribed) encoding Instantaneous Power (`sint16` watts), Cumulative Crank Revolutions (`uint16`, wrapping mod `65536`), and Last Crank Event Time (`uint16` in `1/1024 s` ticks derived from the cadence sensor's last pulse timestamp).

#### Scenario: Encoding Cycling Power Measurement with crank data
- **WHEN** estimated power is `150 W`, cumulative crank revolutions is `42`, and the last crank pulse occurred at `t = 5000 ms`
- **THEN** the `0x2A63` notification sets the Crank Revolution Data Present flag (`0x0020`), encodes power as `150`, cumulative crank revolutions as `42`, and last crank event time as `5120` (`(5000 * 1024) / 1000` mod `65536`)

### Requirement: Cycling Speed and Cadence Service (CSC) telemetry
The fitness BLE subsystem SHALL expose CSC (`0x1816`) with CSC Feature (`0x2A5C`, Read — declaring Crank Revolution Data Supported), Sensor Location (`0x2A5D`, Read), and CSC Measurement (`0x2A5B`, Notify at `1 Hz` when subscribed) encoding the Crank Revolution Data Present flag (`0x02`), Cumulative Crank Revolutions (`uint16`, wrapping mod `65536`), and Last Crank Event Time (`uint16` in `1/1024 s` ticks derived from the cadence sensor's last pulse timestamp).

#### Scenario: Encoding CSC Measurement without drift when stationary
- **WHEN** the rider stops pedaling after revolution `100` at `t = 10000 ms`
- **THEN** subsequent `0x2A5B` notifications continue reporting cumulative crank revolutions `100` and last crank event time `10240` unchanged so receiving watches compute `0 RPM`
