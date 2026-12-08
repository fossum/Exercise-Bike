# controller-pcb Specification

## Purpose

Defines the electrical architecture, power-rail regulation, decoupling, connector interfaces, H-bridge motor driver wiring, and ESP32-C6-DevKitC-1 GPIO assignments for the Exercise-Bike controller carrier PCB.

## Requirements

### Requirement: Power rail regulation and distribution
The controller PCB SHALL accept a `+12V` DC input, step it down to a regulated `+5V` rail via a buck converter module (`Buck_12V_to_5V`) to power the `ESP32-C6-DevKitC-1` and the `Adafruit_TB6612` motor supply (`VM`), and use the ESP32-C6's `+3V3` rail for logic (`VCC`) and potentiometer excitation (`+3V3`, never `+5V`).

#### Scenario: Powering logic and motor rails from 12V bike supply
- **WHEN** `+12V` DC and `GND` are supplied at `J1` (`Bike_Harness_9P`, Pins 8–9)
- **THEN** the buck converter supplies `+5V` to `ESP32-C6-DevKitC-1` and `TB6612` `VM`, and `+3V3` powers `TB6612` logic `VCC` and the potentiometer excitation pin

### Requirement: Motor power decoupling and ADC input filtering
The controller PCB SHALL include a `220 uF` bulk electrolytic capacitor (`C1`) and a `100 nF` ceramic decoupling capacitor (`C2`) across `+5V`/`VM` and `GND` near the motor driver, and a `100 nF` ceramic filter capacitor (`C3`) between `POT_WIPER` and `GND` near the ADC input.

#### Scenario: Filtering motor transients and potentiometer noise
- **WHEN** the resistance motor switches or modulates PWM on `VM`
- **THEN** `C1` and `C2` decouple the `+5V`/`VM` rail locally at `U3`, and `C3` shunts high-frequency noise on `POT_WIPER` to `GND`

### Requirement: Bike harness and peripheral connectors
The controller PCB SHALL provide 2.54 mm (0.1 in) pitch vertical headers matching the bike harnesses 1:1: `J1` (`1x09`, `2.54 mm`) for motor (`MOT_RED` Pin 1, `MOT_BLK` Pin 2), potentiometer (`GND` Pin 3, `POT_WIPER` Pin 4, `+3V3` Pin 5), cadence (`CADENCE` Pin 6, `GND` Pin 7), and `+12V` power input (`+12V` Pin 8, `GND` Pin 9); and `J2` (`1x03`, `2.54 mm`) for the rotary encoder (`ENC_A` Pin 1, `ENC_B` Pin 2, `GND` Pin 3).

#### Scenario: Connecting bike resistance and encoder harnesses
- **WHEN** the bike's 9-pin motor/potentiometer/cadence/12V harness and 3-pin rotary encoder harness are plugged into `J1` and `J2`
- **THEN** all motor, potentiometer, cadence, encoder, and power signals map 1:1 to their corresponding PCB nets without crossing voltage domains

### Requirement: ESP32-C6-DevKitC-1 GPIO assignment
The controller PCB SHALL route `ESP32-C6-DevKitC-1` (`U1`) signals to match the firmware pin contract: `GPIO 2` (`POT_WIPER`), `GPIO 4` (`CADENCE`), `GPIO 5` (`ENC_B`), `GPIO 6` (`ENC_A`), `GPIO 7` (`STBY`), `GPIO 18` (`SCREEN_PWR`), `GPIO 20` (`AIN1`), `GPIO 19` (`AIN2`), and `GPIO 21` (`PWMA`), and SHALL NOT assign `GPIO 8` (onboard RGB LED) or `GPIO 12`/`GPIO 13` (native USB Serial/JTAG).

#### Scenario: Verifying schematic GPIO nets against firmware constants
- **WHEN** the `U1` (`ESP32-C6-DevKitC-1`) symbol connections in the schematic are inspected
- **THEN** every signal net matches `include/pins.h` (`POT_PIN=2`, `CADENCE_PIN=4`, `ENC_PIN_B=5`, `ENC_PIN_A=6`, `PIN_STBY=7`, `SCREEN_PWR_PIN=18`, `PIN_AIN2=19`, `PIN_AIN1=20`, `PIN_PWM=21`) and leaves `GPIO 8`, `GPIO 12`, and `GPIO 13` unconnected

### Requirement: TB6612 H-bridge driver integration
The controller PCB SHALL connect `Adafruit_TB6612` (`U3`) inputs `AIN1`, `AIN2`, `PWMA`, and `STBY` to the corresponding `ESP32-C6-DevKitC-1` GPIO nets and drive `MOT_RED` and `MOT_BLK` on `J1` (Pins 1–2) from motor channel A outputs such that `AIN1=HIGH, AIN2=LOW` increases `POT_WIPER` voltage.

#### Scenario: Enabling and driving the resistance motor via TB6612
- **WHEN** `STBY` (`GPIO 7`) is driven `HIGH`, `PWMA` (`GPIO 21`) is modulated, and `AIN1` (`GPIO 20`) / `AIN2` (`GPIO 19`) are driven `HIGH`/`LOW`
- **THEN** `U3` exits standby and drives `MOT_RED`/`MOT_BLK` to increase the potentiometer ADC reading

### Requirement: Switched 12V screen power passthrough connector
The controller PCB SHALL provide a 2-pin `2.54 mm` (`0.1"`) pitch vertical JST-compatible output connector (`J4`) delivering switched `12 V` display power (`Pin 1 = +12V_SCREEN`, `Pin 2 = GND`) rated for up to `3 A` continuous load while keeping display `GND` solidly tied to the carrier ground plane.

#### Scenario: Connecting the bike display harness to the switched 12V output
- **WHEN** the display's 2-pin `12 V` power cable is plugged into `J4` (`Pin 1 = +12V_SCREEN`, `Pin 2 = GND`)
- **THEN** the display receives switched `+12 V` on Pin 1 referenced directly to common system `GND` on Pin 2 without floating ground paths

### Requirement: High-side P-MOSFET 12V load switch with soft-start and boot-off safety
The controller PCB SHALL switch `+12V_RAW` onto `+12V_SCREEN` using a high-side P-channel MOSFET (`Q1`, `-30 V`, `V_GS(max) >= ±20 V`, `R_DS(on) <= 25 mΩ` at `-10 V`) driven by a logic-level low-side N-channel MOSFET (`Q2`) from `GPIO 18` (`SCREEN_PWR`), with a gate voltage divider (`R4`, `R5`), source-to-gate soft-start capacitor (`C12`), MCU input series resistor (`R6`), boot-off pull-down (`R7`), and inductive turn-off catch diode (`D3`).

#### Scenario: Holding switched 12V safely off during MCU reset and standby
- **WHEN** `+12V_RAW` is applied while `ESP32-C6` is resetting (`GPIO 18` high-impedance) or driving `GPIO 18` `LOW` in standby
- **THEN** `R7` holds `Q2` off, `R4` pulls `Q1` gate to `+12V_RAW`, and `+12V_SCREEN` at `J4` Pin 1 remains unpowered

#### Scenario: Enabling switched 12V with soft-start inrush limiting
- **WHEN** firmware drives `GPIO 18` `HIGH` (`3.3 V`)
- **THEN** `Q2` conducts through `R5`, pulling `Q1` gate down across the `R4`/`R5` divider and `C12` soft-start RC ramp so `+12V_SCREEN` rises smoothly over several milliseconds without exceeding `Q1`'s `V_GS(max)` rating or browning out the MCU

#### Scenario: Clamping inductive turn-off transients on the display harness
- **WHEN** firmware drives `GPIO 18` `LOW` to cut power to a cabled display load
- **THEN** catch Schottky diode `D3` (cathode to `+12V_SCREEN`, anode to `GND`) clamps negative inductive voltage undershoot on `+12V_SCREEN`

### Requirement: Switched 12V power routing, analog isolation, and BOM documentation
The controller PCB SHALL route `+12V_RAW`, `Q1` source/drain, and `+12V_SCREEN` to `J4` Pin 1 with wide copper pours or traces (`>= 1.5 mm` on `1 oz` copper) isolated from analog and sensor signals (`POT_WIPER`, `ENC_A`/`ENC_B`, `CADENCE`), and repository BOM and hardware docs (`hardware/BOM.csv`, `docs/hardware_design.md`, `docs/pinouts.md`) SHALL document `J4`, `Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`, and `GPIO 18`.

#### Scenario: Inspecting carrier PCB layout and BOM for the switched 12V stage
- **WHEN** the carrier PCB layout, `hardware/BOM.csv`, `docs/hardware_design.md`, and `docs/pinouts.md` are reviewed
- **THEN** the `+12V_RAW -> Q1 -> +12V_SCREEN -> J4` path uses `>= 1.5 mm` copper kept away from `POT_WIPER`/encoder/cadence traces, and every added RefDes maps to its exact MPN, package, rating, and role
