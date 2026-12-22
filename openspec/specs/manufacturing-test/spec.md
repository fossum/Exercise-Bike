# manufacturing-test Specification

## Purpose

Defines the staged manufacturing, assembly, and end-of-line test procedures and pass/fail criteria for the Exercise-Bike standalone 5V buck breakout and main controller carrier PCBs, including post-reflow/pre-through-hole SMD verification, module pre-checks, powered rail validation, and firmware functional smoke tests.

## Requirements

### Requirement: Bare-board incoming inspection and continuity checks
The manufacturing test documentation SHALL define incoming visual inspection and unpowered continuity/short-circuit checks for both bare PCBs (`ap63300_5v_breakout` and `echelon_ex5s_controller`) prior to reflow or soldering.

#### Scenario: Inspecting bare PCBs before assembly
- **WHEN** bare `ap63300_5v_breakout` and `echelon_ex5s_controller` PCBs arrive from fabrication
- **THEN** the operator verifies board markings, pad integrity, absence of solder-mask defects or bridged traces, confirms `JP1` is open on the carrier, and confirms open resistance (`> 1 MΩ`) between all power rails, `SW`, and `GND`

### Requirement: Post-reflow pre-through-hole SMD test gate
The manufacturing test documentation SHALL define a post-reflow, pre-through-hole SMD test gate for both the standalone 5V buck breakout (`ap63300_5v_breakout`) and the main controller carrier (`echelon_ex5s_controller`) before any through-hole components are installed.

#### Scenario: Testing the AP63301 buck breakout after reflow and before THT diodes/header
- **WHEN** `ap63300_5v_breakout` completes SMD reflow (`U3`, `L1`, `C1`–`C4`, `C10`–`C11`, `R1`–`R3`) prior to installing `D1`, `D2`, and `J1`
- **THEN** the operator performs visual/AOI inspection, unpowered rail impedance and resistor checks (`R1=158 kΩ`, `R2=30.1 kΩ`, `R3=100 kΩ`), diode-mode checks on `U3`, and current-limited bring-up at `+12V_PROT` (`D1` cathode pad) verifying regulated `4.90 V–5.15 V` at `TP2`

#### Scenario: Testing the carrier PCB SMD switch stage after reflow and before THT parts
- **WHEN** `echelon_ex5s_controller` completes SMD reflow (`Q1`, `Q2`, `R4`–`R7`, `C12`, `R9`) prior to installing `U1`, `U2`, `J1`–`J5`, `C5`–`C9`, `D3`, `R8`, and `BZ1`
- **THEN** the operator performs visual/AOI inspection, unpowered resistance/continuity checks (`R4`–`R7`, `R9`, `JP1` open), body-diode checks on `Q1` and `Q2`, and optional pre-THT high-side switch checks verifying `+12V_SCREEN` is `0 V` when `D7`/`GPIO 44` floats and `~12 V` when driven to `3.3 V`

### Requirement: Pre-assembly breakout and module verification
The manufacturing test documentation SHALL specify standalone bench checks for the completed 4-pin buck breakout (`D1`, `D2`, `J1` installed), `U1` (`Seeed Studio XIAO ESP32S3`), and `U2` (`TB6612FNG`) before carrier PCB installation.

#### Scenario: Verifying the completed 4-pin 5V buck breakout
- **WHEN** `+12V` DC is applied to `J1-1` (`VIN`) and `GND` on a current-limited bench supply after installing `D1`, `D2`, and `J1`
- **THEN** the operator verifies `D1`/`D2` polarity, `VOUT` (`J1-3`/`TP2`) is `4.90 V–5.15 V`, `VOUT_MCU` (`J1-4`/`TP3`) is `4.45 V–4.85 V` (`~4.6 V`), and idle current is low with no overheating

#### Scenario: Verifying Seeed Studio XIAO ESP32S3 before installing U1
- **WHEN** `U1` (`Seeed Studio XIAO ESP32S3`) is powered via USB-C before carrier installation
- **THEN** the operator verifies USB/serial enumeration, onboard `+3V3` regulator output (`3.20 V–3.40 V`), and absence of short circuits on header pins

### Requirement: Post-through-hole assembly and power-rail verification
The manufacturing test documentation SHALL define solder, polarity, and `JP1` inspection, unpowered short checks, and staged current-limited power-on voltage checks after through-hole carrier assembly and before connecting bike harnesses.

#### Scenario: Powering up the assembled carrier without bike harnesses connected
- **WHEN** `+12V` DC is applied to `J1` Pins 8–9 on a current-limited supply with `J1`, `J2`, `J4`, and `J5` unplugged
- **THEN** the operator confirms `+12V_RAW`, `+5V_MOTOR` (`4.90 V–5.15 V`), `+5V_LOGIC` (`4.45 V–4.85 V` with 4-pin breakout and `JP1` open), `+3V3` at `J1` Pin 5 (`3.20 V–3.40 V`, never `5 V`), and `+12V_SCREEN` at `J4` Pin 1 is `0 V` while unflashed/in reset

### Requirement: End-of-line functional and safety verification
The manufacturing test documentation SHALL specify end-of-line firmware flashing, sensor/actuator/display/LED/buzzer functional checks, BLE advertising verification, and a safety checklist matching `include/pins.h` and `docs/pinouts.md`.

#### Scenario: Running end-of-line functional smoke tests on XIAO ESP32S3 carrier
- **WHEN** the assembled controller carrier PCB is flashed with `seeed_xiao_esp32s3` firmware and tested with a bench harness or bike harness
- **THEN** the operator verifies `POT_WIPER` (`D2`/`GPIO 3`), `CADENCE` (`D0`/`GPIO 1`), `ENC_A`/`ENC_B` (`D4`/`D5`), motor direction logic (`'s'`, `'f'` increases ADC, `'r'` decreases ADC on `STBY`/`AIN1`/`AIN2`/`PWMA`), `J4` switched `+12V_SCREEN` (`D7`/`GPIO 44`), `J5` frame LED (`D1`/`GPIO 2`), `BZ1` wake piezo (`D6`/`GPIO 43`), and BLE advertising (`ECHEX-5s-109843`)

### Requirement: Manufacturing test record template
The manufacturing test documentation SHALL include a concise pass/fail test record template capturing board revisions, serial/unit ID, operator/date, measured rail voltages, and stage-by-stage pass/fail results for both PCBs.

#### Scenario: Recording results for a completed build
- **WHEN** a controller PCB set completes manufacturing testing
- **THEN** the operator can record quantitative measurements (`TP2`, `VOUT`, `VOUT_MCU`, `+12V_RAW`, `+5V_MOTOR`, `+5V_LOGIC`, `+3V3`, `+12V_SCREEN`, idle current) and pass/fail status for every stage using the template
