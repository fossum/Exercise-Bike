# power-regulation Specification

## Purpose

Defines the 12V-to-5V synchronous buck power regulation stage, reverse-polarity input protection, split-rail motor/logic isolation, standalone breakout interface, and PCB layout constraints for the exercise bike controller hardware.

## Requirements

### Requirement: 12V-to-5V synchronous buck regulation with 3A headroom
The power regulation stage SHALL step down the protected 12V supply (`+12V_PROT`) to a nominal `5.0V` rail (`+5V_BUCK_MAIN`) using a Diodes Inc. `AP63300QWU-7` (TSOT-23-6, 3.8V–32V input, 500 kHz PFM/PWM) synchronous buck converter rated for `3A` continuous output with a target efficiency of `90%+`, using 50V-rated input passives (`C1`, `C3`, `C4`) so the buck sub-circuit remains reusable across the full 32V input range.

#### Scenario: Feedback network sets nominal 5.0V output
- **WHEN** `U3` (`AP63300QWU-7`, `V_FB = 0.8V` reference) is configured with `R1 = 158kΩ` (1%, `+5V_BUCK_MAIN` to `FB`), `R2 = 30.1kΩ` (1%, `FB` to `GND`), and feedforward capacitor `C4 = 47pF` (50V C0G/NP0, across `R1`)
- **THEN** the regulated output voltage is `V_OUT = 0.8V × (1 + 158kΩ / 30.1kΩ) = 4.999V` nominal

#### Scenario: Power stage passives support 3A continuous load and low ripple
- **WHEN** `U3` is paired with shielded inductor `L1 = 6.8µH` (`SRR1260-6R8Y`, 6.3A `I_sat`, 18mΩ DCR, or compact equivalent `SPM6545VT-6R8M-D`), input bulk capacitor `C1 = 10µF` (50V X7R, 1210), parallel output capacitors `C2A || C2B = 2 × 22µF` (16V X5R, 1206 = 44µF nominal), and bootstrap capacitor `C3 = 100nF` (50V X7R, 0805, `BST` to `SW`)
- **THEN** the regulator sustains `3A` continuous output without inductor saturation and supports up to `32V` DC input on reuse

#### Scenario: Automatic startup via precision enable pin
- **WHEN** `U3` Pin 2 (`EN`, 35V-rated, 1.18V rising threshold) is tied to `+12V_PROT` through a `100kΩ` pull-up resistor or left floating
- **THEN** the regulator starts automatically when `+12V_PROT` rises above the UVLO/POR threshold

### Requirement: Input reverse-polarity protection on the 12V rail
The controller power input SHALL include a series Schottky diode `D1` (`1N5822RLG`, 40V, 3A, DO-201AD) between the bike's raw `+12V` power input (`+12V_RAW`) and the protected supply rail (`+12V_PROT`) feeding `U3`.

#### Scenario: Normal forward 12V power input
- **WHEN** `+12V_RAW` is applied with correct polarity from the bike's 12V power brick
- **THEN** `D1` conducts forward current to `+12V_PROT` with a low Schottky forward voltage drop and supplies `C1` and `U3` Pin 3 (`VIN`)

#### Scenario: Reversed 12V power input polarity
- **WHEN** the 12V power input is accidentally connected with reversed polarity
- **THEN** `D1` blocks reverse current flow and protects `U3`, `C1`, and downstream 5V circuitry from reverse-voltage damage

### Requirement: Split-rail isolation between motor and logic subsystems
The regulated `+5V_BUCK_MAIN` rail SHALL split into an unfiltered motor branch (`+5V_MOTOR`) feeding `U2` (`TB6612FNG` `VM`) and a diode-isolated logic branch (`+5V_LOGIC` / `+5V_ESP32`) feeding `U1` (`ESP32-C6-DevKitC-1` `5V` pin) through `D2` (`1N5819-E3/54`, 40V, 1A Schottky), with dedicated local bulk and high-frequency decoupling on each branch and ADC filtering on the potentiometer wiper.

#### Scenario: Motor current transient occurs during resistance adjustment
- **WHEN** `U2` (`TB6612FNG`) draws a high transient or stall current pulse from `+5V_MOTOR` (buffered locally by `C5 = 470µF/25V` low-ESR and `C7 = 100nF/50V`)
- **THEN** `D2` prevents the motor branch from discharging `C6` (`470µF/25V` low-ESR) and `C8` (`100nF/50V`) on `+5V_LOGIC`, preventing `ESP32-C6` brownout resets

#### Scenario: Logic rail operating voltage under Schottky forward drop
- **WHEN** `+5V_BUCK_MAIN` is regulated to `5.0V` and passes through `D2` (`1N5819-E3/54`) to `+5V_LOGIC`
- **THEN** `U1` (`ESP32-C6-DevKitC-1`) receives approximately `4.6V` at its `5V` input pin, remaining comfortably within the dropout margin of its onboard `3.3V` LDO

#### Scenario: Potentiometer ADC input filtering
- **WHEN** the resistance potentiometer wiper connects to `ESP32-C6` `GPIO 2` (`POT_WIPER`)
- **THEN** a `100nF` 50V X7R capacitor (`C9`) is retained between `POT_WIPER` and `GND` to filter high-frequency switching and motor noise before ADC sampling

### Requirement: Explicit H-bridge standby pin connection
The main controller schematic SHALL wire `ESP32-C6` `GPIO 7` (`PIN_STBY`) directly to `U2` (`TB6612FNG`) `STBY` rather than relying on a floating pull-up, enabling firmware-controlled H-bridge standby when the resistance motor is idle.

#### Scenario: Motor driver enters idle state
- **WHEN** firmware drives `GPIO 7` (`PIN_STBY`) `LOW` in the `Stopped` motor state
- **THEN** `U2` (`TB6612FNG`) enters hardware standby mode, reducing idle power draw and preventing unintended motor actuation

### Requirement: Standalone reusable AP63300 breakout board sub-project
The hardware repository SHALL include a standalone KiCad 7/8 sub-project under `hardware/ap63300_breakout/` (`ap63300_5v_breakout.kicad_pro`, `.kicad_sch`, `.kicad_pcb`) containing only the `AP63300QWU-7` buck stage (`U3`, `L1`, `C1`, `C2A`, `C2B`, `C3`, `C4`, `R1`, `R2`) broken out to a single `1×4` `2.54mm` (`0.1"`) pin header (`VIN`, `GND`, `EN`, `VOUT`).

#### Scenario: Breadboard prototyping and cross-project reuse
- **WHEN** the standalone breakout board is populated with the specified 50V-rated input passives and `1×4` `0.1"` header
- **THEN** it plugs directly into standard `0.1"` breadboards or a matching 4-pin socket on a carrier PCB and operates across the `AP63300QWU-7` input range up to `32V`

### Requirement: PCB layout and EMI/ADC noise-isolation constraints
Both the standalone breakout PCB and the main controller PCB SHALL enforce switching-regulator layout rules for hot-loop minimization, ground plane integrity, thermal/current handling, and analog/sensor noise isolation.

#### Scenario: Input hot-loop and switching node geometry
- **WHEN** placing and routing `U3`, `C1`, `L1`, and `C3` on the PCB
- **THEN** `C1` (`10µF` 50V) is placed within `< 2mm` of `U3` Pin 3 (`VIN`) and Pin 4 (`GND`), and the `SW` (Pin 5) copper polygon is kept compact to minimize radiated EMI

#### Scenario: Ground plane integrity and thermal dissipation
- **WHEN** laying out the PCB copper layers
- **THEN** the bottom layer (`B.Cu`) provides an uninterrupted solid ground pour with multiple GND stitching vias immediately adjacent to `U3` Pin 4 (`GND`) and the ground pads of `C1`, `C2A`, and `C2B`

#### Scenario: High-current copper pours for 3A capacity
- **WHEN** routing `VIN`, `SW`, `+5V_BUCK_MAIN`, and `+5V_MOTOR` on `1 oz` copper
- **THEN** wide copper polygons with a minimum width of `1.5mm` (rather than thin traces) are used to support `3A` continuous current and thermal dissipation

#### Scenario: Analog and sensor trace isolation from switching node
- **WHEN** routing `POT_WIPER` (`GPIO 2`), `ENC_A`/`ENC_B` (`GPIO 6`/`GPIO 5`), and `CADENCE` (`GPIO 4`) on the main controller PCB
- **THEN** those traces are routed away from `L1` and the `SW` switching node to prevent inductive coupling into 12-bit ADC readings and interrupt inputs

### Requirement: Hardware BOM and split-rail documentation
Repository documentation (`README.md`, `BOM.csv`, and hardware pinout docs) SHALL list the exact DigiKey-sourced manufacturer part numbers (MPNs) for the 5V buck stage and rail-isolation components and document the split-rail topology (`+5V_MOTOR` vs. diode-isolated `+5V_LOGIC` at ~4.6V).

#### Scenario: Sourcing components for assembly
- **WHEN** a contributor consults the hardware BOM and documentation
- **THEN** every component RefDes (`U3`, `L1`, `C1`–`C9`, `R1`, `R2`, `D1`, `D2`) maps to its exact MPN, package, electrical rating, and circuit role, and the ~4.6V `+5V_LOGIC` rail drop is explicitly explained
