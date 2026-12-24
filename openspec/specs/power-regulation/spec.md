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
The standalone `ap63300_5v_breakout` power input SHALL include a series Schottky diode `D1` (`1N5822RLG`, 40V, 3A, DO-201AD) between header Pin 1 (`+12V_RAW` / `VIN`) and the protected internal supply rail (`+12V_PROT`) feeding `U3`, protecting both standalone breadboard usage and the main controller carrier board when the breakout is installed.

#### Scenario: Normal forward 12V power input
- **WHEN** `+12V_RAW` is applied with correct polarity at breakout Pin 1 (`VIN`, supplied by the bike's 12V power brick via `J1` Pin 8 on the main controller)
- **THEN** `D1` conducts forward current to `+12V_PROT` with a low Schottky forward voltage drop and supplies `C1` and `U3` Pin 3 (`VIN`)

#### Scenario: Reversed 12V power input polarity
- **WHEN** the 12V power input is accidentally connected with reversed polarity at breakout Pin 1 (`VIN`)
- **THEN** `D1` blocks reverse current flow and protects `U3`, `C1`, and downstream 5V circuitry from reverse-voltage damage

### Requirement: Split-rail isolation between motor and logic subsystems
The regulated `+5V_BUCK_MAIN` rail on the standalone breakout SHALL split into an unisolated primary 5V branch (`VOUT` on Pin 3, feeding `+5V_MOTOR` / `U2` `TB6612FNG` `VM`) and a diode-isolated microcontroller branch (`VOUT_MCU` on Pin 4, feeding `+5V_LOGIC` / `U1` `ESP32-C6-DevKitC-1` `5V`) through `D2` (`1N5819-E3/54`, 40V, 1A Schottky) with local decoupling on the breakout, complemented on the main controller carrier PCB by dedicated local bulk (`C5`/`C6`) and high-frequency (`C7`/`C8`) decoupling on each branch and ADC filtering (`C9`) on the potentiometer wiper.

#### Scenario: Motor current transient occurs during resistance adjustment
- **WHEN** `U2` (`TB6612FNG`) draws a high transient or stall current pulse from `+5V_MOTOR` (supplied by breakout Pin 3 and buffered locally on the carrier by `C5 = 470µF/25V` low-ESR and `C7 = 100nF/50V`)
- **THEN** `D2` on the breakout prevents the motor branch from discharging the breakout's local `VOUT_MCU` decoupling and the carrier's `C6` (`470µF/25V` low-ESR) and `C8` (`100nF/50V`) on `+5V_LOGIC`, preventing `ESP32-C6` brownout resets

#### Scenario: Logic rail operating voltage under Schottky forward drop
- **WHEN** `+5V_BUCK_MAIN` is regulated to `5.0V` and passes through `D2` (`1N5819-E3/54`) to Pin 4 (`VOUT_MCU` / `+5V_LOGIC`)
- **THEN** `U1` (`ESP32-C6-DevKitC-1`) receives approximately `4.6V` at its `5V` input pin, remaining comfortably within the dropout margin of its onboard `3.3V` LDO

#### Scenario: Potentiometer ADC input filtering
- **WHEN** the resistance potentiometer wiper connects to `ESP32-C6` `GPIO 2` (`POT_WIPER`)
- **THEN** a `100nF` 50V X7R capacitor (`C9`) is retained between `POT_WIPER` and `GND` on the main controller PCB to filter high-frequency switching and motor noise before ADC sampling

### Requirement: Explicit H-bridge standby pin connection
The main controller schematic SHALL wire `ESP32-C6` `GPIO 7` (`PIN_STBY`) directly to `U2` (`TB6612FNG`) `STBY` rather than relying on a floating pull-up, enabling firmware-controlled H-bridge standby when the resistance motor is idle.

#### Scenario: Motor driver enters idle state
- **WHEN** firmware drives `GPIO 7` (`PIN_STBY`) `LOW` in the `Stopped` motor state
- **THEN** `U2` (`TB6612FNG`) enters hardware standby mode, reducing idle power draw and preventing unintended motor actuation

### Requirement: Standalone reusable AP63300 breakout board sub-project
The hardware repository SHALL include a standalone KiCad 7/8 sub-project under `hardware/ap63300_breakout/` (`ap63300_5v_breakout.kicad_pro`, `.kicad_sch`, `.kicad_pcb`) containing the complete self-protected `AP63300QWU-7` buck stage and logic-isolation stage (`U3`, `L1`, `C1`, `C2A`, `C2B`, `C3`, `C4`, `R1`, `R2`, `R3`, `D1`, `D2`, and local `VOUT_MCU` decoupling) broken out to a single `1×4` `2.54mm` (`0.1"`) pin header ordered `Pin 1 = VIN`, `Pin 2 = GND`, `Pin 3 = VOUT`, `Pin 4 = VOUT_MCU`, with `U3` Pin 2 (`EN`) pulled up for automatic startup (`R3 = 100kΩ` to `+12V_PROT`) and exposed on a separate off-header test pad (`TP_EN`).

#### Scenario: Breadboard prototyping and cross-project reuse
- **WHEN** the standalone breakout board is populated with the specified 50V-rated input passives, `D1`, `D2`, local `VOUT_MCU` decoupling, and `1×4` `0.1"` header
- **THEN** it plugs directly into standard `0.1"` breadboards or a matching 4-pin carrier socket, starts automatically via `R3`, and operates across the `AP63300QWU-7` input range up to `32V`

#### Scenario: Drop-in compatibility with standard 3-pin 12V-to-5V regulators
- **WHEN** only Pins 1–3 (`VIN`, `GND`, `VOUT`) of the breakout's `1×4` `2.54mm` header are inspected
- **THEN** their pin order and `2.54mm` spacing match standard 3-pin 12V-to-5V regulator modules (7805 / R-78 / drop-in buck pinout), allowing a host board wired for Pins 1–3 to accept either module without pin swapping

#### Scenario: Supplying isolated microcontroller power via Pin 4
- **WHEN** a host circuit connects its microcontroller `5V` input to Pin 4 (`VOUT_MCU`) while high-current loads draw from Pin 3 (`VOUT`)
- **THEN** Pin 4 delivers diode-isolated, locally decoupled `~4.6V` power protected from voltage sags on Pin 3, and `TP_EN` remains accessible off-header if external enable control is needed

### Requirement: Main controller 4-pin regulator socket with 3-pin bridge fallback
The main controller KiCad project (`hardware/echelon_ex5s_controller/`) SHALL replace the embedded discrete `AP63300QWU-7` buck stage with a `1×4` `2.54mm` (`0.1"`) regulator module socket (`Pin 1 = +12V_RAW`, `Pin 2 = GND`, `Pin 3 = +5V_MOTOR`, `Pin 4 = +5V_LOGIC`) and an open-by-default Pin 3↔Pin 4 bridge (`JP1`, solder jumper or 2-pin jumper header) so the board accepts either the 4-pin `ap63300_5v_breakout` module or a standard 3-pin 12V-to-5V regulator (`VIN`, `GND`, `VOUT`) on Pins 1–3.

#### Scenario: Populating the main controller with the 4-pin AP63300 breakout
- **WHEN** the standalone `ap63300_5v_breakout` module is installed in the controller's `1×4` regulator socket with `JP1` left open
- **THEN** Pin 1 receives `+12V_RAW` from `J1` Pin 8, Pin 2 connects to `GND`, Pin 3 supplies `+5V_MOTOR` directly to `TB6612FNG` `VM` (`C5`/`C7`), and Pin 4 supplies the diode-isolated `+5V_LOGIC` (`~4.6V`) to `ESP32-C6-DevKitC-1` `5V` (`C6`/`C8`)

#### Scenario: Falling back to a standard 3-pin 12V-to-5V regulator
- **WHEN** a standard 3-pin 12V-to-5V regulator (`Pin 1 = VIN`, `Pin 2 = GND`, `Pin 3 = VOUT`) is installed in Pins 1–3 of the controller's `1×4` socket (leaving Pin 4 unpopulated) and `JP1` is bridged
- **THEN** `JP1` shorts Pin 3 (`+5V_MOTOR`) to Pin 4 (`+5V_LOGIC`), supplying regulated `5V` from the 3-pin regulator to both `TB6612FNG` `VM` and `ESP32-C6-DevKitC-1` `5V`

### Requirement: PCB layout and EMI/ADC noise-isolation constraints
Both the standalone breakout PCB and the main controller carrier PCB SHALL enforce switching-regulator layout rules for hot-loop minimization, ground plane integrity, thermal/current handling, and analog/sensor noise isolation.

#### Scenario: Input hot-loop and switching node geometry
- **WHEN** placing and routing `U3`, `C1`, `L1`, and `C3` on the standalone breakout PCB
- **THEN** `C1` (`10µF` 50V) is placed within `< 2mm` of `U3` Pin 3 (`VIN`) and Pin 4 (`GND`), and the `SW` (Pin 5) copper polygon is kept compact to minimize radiated EMI

#### Scenario: Ground plane integrity and thermal dissipation
- **WHEN** laying out the PCB copper layers on both the breakout and the main controller carrier
- **THEN** the bottom layer (`B.Cu`) provides an uninterrupted solid ground pour with multiple GND stitching vias immediately adjacent to `U3` Pin 4 (`GND`) and the ground pads of `C1`, `C2A`, and `C2B` on the breakout

#### Scenario: High-current copper pours for 3A capacity
- **WHEN** routing `VIN`, `+12V_PROT`, `SW`, `+5V_BUCK_MAIN` (`VOUT`), and `+5V_MOTOR` on `1 oz` copper
- **THEN** wide copper polygons or traces with a minimum width of `1.5mm` (rather than thin traces) are used to support `3A` continuous current and thermal dissipation

#### Scenario: Analog and sensor trace isolation from switching node
- **WHEN** routing `POT_WIPER` (`GPIO 2`), `ENC_A`/`ENC_B` (`GPIO 6`/`GPIO 5`), and `CADENCE` (`GPIO 4`) on the main controller carrier PCB
- **THEN** those traces are routed away from the regulator module socket and high-current `+12V`/`+5V_MOTOR` paths to prevent inductive coupling into 12-bit ADC readings and interrupt inputs

### Requirement: Hardware BOM and split-rail documentation
Repository documentation (`README.md`, `docs/hardware_design.md`, and `hardware/BOM.csv`) SHALL list the exact DigiKey-sourced manufacturer part numbers (MPNs) and board assignments (`Breakout Only`, `Main Controller`, or `Both`) for the 5V buck breakout and carrier isolation/decoupling components, document the `1×4` (`VIN`, `GND`, `VOUT`, `VOUT_MCU`) header pinout and `TP_EN` pad, and explain both the `~4.6V` `+5V_LOGIC` rail drop and the `JP1` Pin 3↔Pin 4 bridge for 3-pin regulator fallback.

#### Scenario: Sourcing components for assembly
- **WHEN** a contributor consults the hardware BOM and documentation
- **THEN** every component RefDes on both the breakout (`U3`, `L1`, `C1`–`C4`, `R1`–`R3`, `D1`, `D2`, breakout `VOUT_MCU` decoupling, `J1`, `TP_EN`) and the main controller (`U1`, `U2`, `J1`–`J3`, `JP1`, `C5`–`C9`) maps to its exact MPN, package, electrical rating, board assignment, and circuit role, and both the `~4.6V` `+5V_LOGIC` rail drop and the 3-pin `JP1` bridge option are explicitly explained

### Requirement: Silkscreen directional and Pin 1 indicators on breakout diodes and IC
The standalone AP63300 5V buck breakout PCB (`hardware/ap63300_breakout/ap63300_5v_breakout.kicad_pcb`) SHALL display unambiguous front-silkscreen (`F.SilkS`) body outlines and orientation indicators on every diode (`D1`, `D2`) and the buck regulator IC (`U3`), clear of copper pads and legible after soldering.

#### Scenario: Identifying cathode orientation on reverse-polarity protection diode D1
- **WHEN** `D1` (`1N5822RLG`, `DO-201AD`) on `ap63300_5v_breakout.kicad_pcb` is inspected on `F.SilkS`
- **THEN** the footprint includes a silkscreen body outline, clearance-safe lead lines, and a prominent cathode band/bar (`>= 0.25 mm` stroke width) at the cathode (`Pad 1`, `/+12V_PROT`) end

#### Scenario: Identifying cathode orientation on rail-isolation diode D2
- **WHEN** `D2` (`1N5819-E3/54`, `DO-41`, rotated `90°`) on `ap63300_5v_breakout.kicad_pcb` is inspected on `F.SilkS`
- **THEN** the footprint includes a silkscreen body outline, clearance-safe lead lines, and a prominent cathode band/bar (`>= 0.25 mm` stroke width) at the cathode (`Pad 1`, `/VOUT_MCU`) end

#### Scenario: Identifying Pin 1 orientation on buck regulator U3
- **WHEN** `U3` (`AP63300QWU-7`, `TSOT-23-6`) on `ap63300_5v_breakout.kicad_pcb` is inspected on `F.SilkS`
- **THEN** `U3` displays silkscreen body bars and a Pin 1 dot adjacent to `Pad 1` (`/FB`) with clear pad separation, while the non-XH `J1` (`Breakout_1x4`) header relies on its board legend (`VIN GND 5V MCU`) without a Pin 1 dot

#### Scenario: Excluding non-polarized passive components on the breakout
- **WHEN** non-polarized SMD ceramic capacitors (`C1`, `C2A`, `C2B`, `C3`, `C4`, `C10`, `C11`), resistors (`R1`–`R3`), and shielded inductor (`L1`) on `ap63300_5v_breakout.kicad_pcb` are inspected
- **THEN** no polarity markings are required because they are symmetric/bidirectional components
