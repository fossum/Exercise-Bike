# Spec Delta

## ADDED Requirements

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

## MODIFIED Requirements

### Requirement: ESP32-C6-DevKitC-1 GPIO assignment
The controller PCB SHALL route `ESP32-C6-DevKitC-1` (`U1`) signals to match the firmware pin contract: `GPIO 2` (`POT_WIPER`), `GPIO 4` (`CADENCE`), `GPIO 5` (`ENC_B`), `GPIO 6` (`ENC_A`), `GPIO 7` (`STBY`), `GPIO 18` (`SCREEN_PWR`), `GPIO 20` (`AIN1`), `GPIO 19` (`AIN2`), and `GPIO 21` (`PWMA`), and SHALL NOT assign `GPIO 8` (onboard RGB LED) or `GPIO 12`/`GPIO 13` (native USB Serial/JTAG).

#### Scenario: Verifying schematic GPIO nets against firmware constants
- **WHEN** the `U1` (`ESP32-C6-DevKitC-1`) symbol connections in the schematic are inspected
- **THEN** every signal net matches `include/pins.h` (`POT_PIN=2`, `CADENCE_PIN=4`, `ENC_PIN_B=5`, `ENC_PIN_A=6`, `PIN_STBY=7`, `SCREEN_PWR_PIN=18`, `PIN_AIN2=19`, `PIN_AIN1=20`, `PIN_PWM=21`) and leaves `GPIO 8`, `GPIO 12`, and `GPIO 13` unconnected
