# controller-pcb Specification

## Purpose

Defines the mechanical envelope, mounting holes, electrical architecture, power-rail regulation, decoupling, connector interfaces, H-bridge motor driver wiring, Frame Status LED drive, switched 12V screen power stage, and Seeed Studio XIAO ESP32S3 GPIO assignments for the Exercise-Bike controller carrier PCB.

## Requirements

### Requirement: Mechanical outline and mounting holes matching the original board
The controller carrier PCB SHALL measure `70.0 mm × 55.0 mm` edge-to-edge and include four non-plated through-hole (`NPTH`) mounting holes (`H1`–`H4`) with `2.5 mm` drill diameter spaced `62.0 mm` apart along the long (`70.0 mm`) side and `48.0 mm` apart along the short (`55.0 mm`) side (`4.0 mm` inset from the `55.0 mm` edges, `3.5 mm` inset from the `70.0 mm` edges), with copper traces and component courtyards kept clear of the screw-head keepout zones.

#### Scenario: Verifying mechanical drop-in fit to the original bike mounting bosses
- **WHEN** `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` `Edge.Cuts` and `H1`–`H4` footprints are inspected
- **THEN** the board outline is `70.0 mm × 55.0 mm` and `H1`–`H4` are `2.5 mm` non-plated holes on a `62.0 mm × 48.0 mm` rectangular pattern

### Requirement: Power rail regulation and distribution
The controller PCB SHALL accept a `+12V` DC input (`+12V_RAW`), step it down to regulated `+5V_MOTOR` (`5.0 V`) and diode-isolated `+5V_LOGIC` (`~4.6 V`) rails via a `1×4` `2.54 mm` regulator socket (`J3`, with open-by-default 3-pin fallback bridge `JP1`), power `U1` (`Seeed_XIAO_ESP32S3`) from `+5V_LOGIC` and `U2` (`Adafruit_TB6612`) `VM` from `+5V_MOTOR`, and use the XIAO's `+3V3` rail for logic (`VCC`) and potentiometer excitation (`+3V3`, never `+5V`).

#### Scenario: Powering logic and motor rails from 12V bike supply
- **WHEN** `+12V` DC and `GND` are supplied at `J1` (`Bike_9Pin`, Pins 8–9)
- **THEN** the regulator on `J3` supplies `+5V_MOTOR` to `U2` `VM` and `+5V_LOGIC` to `U1` `5V`, and `+3V3` powers `U2` logic `VCC` and the potentiometer excitation pin

### Requirement: Motor power decoupling and ADC input filtering
The controller PCB SHALL include local bulk (`C5`, `C6`: `470 uF` 25V) and high-frequency (`C7`, `C8`: `100 nF` 50V) decoupling capacitors on `+5V_MOTOR` and `+5V_LOGIC`, and a `100 nF` ceramic filter capacitor (`C9`) between `POT_WIPER` and `GND` near the ADC input.

#### Scenario: Filtering motor transients and potentiometer noise
- **WHEN** the resistance motor switches or modulates PWM on `VM`
- **THEN** `C5`/`C7` decouple `+5V_MOTOR` at `U2`, `C6`/`C8` decouple `+5V_LOGIC` at `U1`, and `C9` shunts high-frequency noise on `POT_WIPER` to `GND`

### Requirement: Bike harness and peripheral connectors
The controller PCB SHALL provide 2.54 mm (0.1 in) pitch vertical headers matching the bike harnesses 1:1: `J1` (`1x09`, `2.54 mm`) for motor (`MOTOR_A_POS` Pin 1, `MOTOR_A_NEG` Pin 2), potentiometer (`GND` Pin 3, `POT_WIPER` Pin 4, `+3V3` Pin 5), cadence (`CADENCE` Pin 6, `GND` Pin 7), and `+12V` power input (`+12V_RAW` Pin 8, `GND` Pin 9); `J2` (`1x03`, `2.54 mm`) for the rotary encoder (`ENC_A` Pin 1, `ENC_B` Pin 2, `GND` Pin 3); and `J5` (`1x02`, `2.54 mm`) for the frame status LED (`GND` cathode Pin 1, `FRAME_LED_ANODE` Pin 2 driven through series current-limiting resistor `R8` = `100 Ω`).

#### Scenario: Connecting bike resistance, encoder, and frame LED harnesses
- **WHEN** the bike's 9-pin motor/potentiometer/cadence/12V harness, 3-pin rotary encoder harness, and 2-pin frame LED harness are plugged into `J1`, `J2`, and `J5`
- **THEN** all motor, potentiometer, cadence, encoder, frame LED, and power signals map 1:1 to their corresponding PCB nets without crossing voltage domains

### Requirement: Seeed Studio XIAO ESP32S3 GPIO assignment
The controller PCB SHALL route `Seeed_XIAO_ESP32S3` (`U1`) signals to match the `ARDUINO_XIAO_ESP32S3` firmware pin contract in `include/pins.h`: `D0`/`GPIO 1` (`CADENCE`), `D1`/`GPIO 2` (`FRAME_LED` via `R8` `100 Ω`), `D2`/`GPIO 3` (`POT_WIPER`), `D3`/`GPIO 4` (`PIN_PWM`), `D4`/`GPIO 5` (`ENC_A`), `D5`/`GPIO 6` (`ENC_B`), `D6`/`GPIO 43` (`BUZZER` via `R9` `100 Ω` to passive piezo `BZ1`), `D7`/`GPIO 44` (`SCREEN_PWR`), `D8`/`GPIO 7` (`PIN_AIN2`), `D9`/`GPIO 8` (`PIN_AIN1`), and `D10`/`GPIO 9` (`PIN_STBY`).

#### Scenario: Verifying schematic GPIO nets against firmware constants
- **WHEN** the `U1` (`Seeed_XIAO_ESP32S3`) symbol connections in the schematic are inspected
- **THEN** every signal net matches `include/pins.h` under `ARDUINO_XIAO_ESP32S3` (`CADENCE_PIN=1`, `FRAME_LED_PIN=2`, `POT_PIN=3`, `PIN_PWM=4`, `ENC_PIN_A=5`, `ENC_PIN_B=6`, `PIN_AIN2=7`, `PIN_AIN1=8`, `PIN_STBY=9`, `BUZZER_PIN=43`, `SCREEN_PWR_PIN=44`)

### Requirement: TB6612 H-bridge driver integration
The controller PCB SHALL connect `Adafruit_TB6612` (`U2`) inputs `AIN1`, `AIN2`, `PWMA`, and `STBY` to the corresponding `Seeed_XIAO_ESP32S3` GPIO nets and drive `MOTOR_A_POS` and `MOTOR_A_NEG` on `J1` (Pins 1–2) from motor channel A outputs such that `AIN1=HIGH, AIN2=LOW` increases `POT_WIPER` voltage.

#### Scenario: Enabling and driving the resistance motor via TB6612
- **WHEN** `PIN_STBY` (`D10`/`GPIO 9`) is driven `HIGH`, `PIN_PWM` (`D3`/`GPIO 4`) is modulated, and `PIN_AIN1` (`D9`/`GPIO 8`) / `PIN_AIN2` (`D8`/`GPIO 7`) are driven `HIGH`/`LOW`
- **THEN** `U2` exits standby and drives `MOTOR_A_POS`/`MOTOR_A_NEG` to increase the potentiometer ADC reading

### Requirement: Switched 12V screen power passthrough connector
The controller PCB SHALL provide a 2-pin `2.54 mm` (`0.1"`) pitch vertical JST-compatible output connector (`J4`) delivering switched `12 V` display power (`Pin 1 = +12V_SCREEN`, `Pin 2 = GND`) rated for up to `3 A` continuous load while keeping display `GND` solidly tied to the carrier ground plane.

#### Scenario: Connecting the bike display harness to the switched 12V output
- **WHEN** the display's 2-pin `12 V` power cable is plugged into `J4` (`Pin 1 = +12V_SCREEN`, `Pin 2 = GND`)
- **THEN** the display receives switched `+12 V` on Pin 1 referenced directly to common system `GND` on Pin 2 without floating ground paths

### Requirement: High-side P-MOSFET 12V load switch with soft-start and boot-off safety
The controller PCB SHALL switch `+12V_RAW` onto `+12V_SCREEN` using a high-side P-channel MOSFET (`Q1`, `-30 V`, `V_GS(max) >= ±20 V`, `R_DS(on) <= 25 mΩ` at `-10 V`) driven by a logic-level low-side N-channel MOSFET (`Q2`) from `D7`/`GPIO 44` (`SCREEN_PWR`), with a gate voltage divider (`R4`, `R5`), source-to-gate soft-start capacitor (`C12`), MCU input series resistor (`R6`), boot-off pull-down (`R7`), and inductive turn-off catch diode (`D3`).

#### Scenario: Holding switched 12V safely off during MCU reset and standby
- **WHEN** `+12V_RAW` is applied while `Seeed_XIAO_ESP32S3` is resetting (`D7`/`GPIO 44` high-impedance) or driving `D7`/`GPIO 44` `LOW` in standby
- **THEN** `R7` holds `Q2` off, `R4` pulls `Q1` gate to `+12V_RAW`, and `+12V_SCREEN` at `J4` Pin 1 remains unpowered

#### Scenario: Enabling switched 12V with soft-start inrush limiting
- **WHEN** firmware drives `D7`/`GPIO 44` `HIGH` (`3.3 V`)
- **THEN** `Q2` conducts through `R5`, pulling `Q1` gate down across the `R4`/`R5` divider and `C12` soft-start RC ramp so `+12V_SCREEN` rises smoothly over several milliseconds without exceeding `Q1`'s `V_GS(max)` rating or browning out the MCU

#### Scenario: Clamping inductive turn-off transients on the display harness
- **WHEN** firmware drives `D7`/`GPIO 44` `LOW` to cut power to a cabled display load
- **THEN** catch Schottky diode `D3` (cathode to `+12V_SCREEN`, anode to `GND`) clamps negative inductive voltage undershoot on `+12V_SCREEN`

### Requirement: Switched 12V power routing, analog isolation, and BOM documentation
The controller PCB SHALL route `+12V_RAW`, `Q1` source/drain, and `+12V_SCREEN` to `J4` Pin 1 with wide copper pours or traces (`>= 1.5 mm` on `1 oz` copper) isolated from analog and sensor signals (`POT_WIPER`, `ENC_A`/`ENC_B`, `CADENCE`), and repository BOM and hardware docs (`hardware/BOM.csv`, `docs/hardware_design.md`, `docs/pinouts.md`) SHALL document `J4`, `Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`, and `D7`/`GPIO 44`.

#### Scenario: Inspecting carrier PCB layout and BOM for the switched 12V stage
- **WHEN** the carrier PCB layout, `hardware/BOM.csv`, `docs/hardware_design.md`, and `docs/pinouts.md` are reviewed
- **THEN** the `+12V_RAW -> Q1 -> +12V_SCREEN -> J4` path uses `>= 1.5 mm` copper kept away from `POT_WIPER`/encoder/cadence traces, and every added RefDes maps to its exact MPN, package, rating, and role

### Requirement: Optional unswitched 12V passthrough to J4 via solder bridge
The controller carrier PCB (`hardware/echelon_ex5s_controller/`) SHALL include an open-by-default 2-pad solder bridge jumper (`JP2`, `SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm`) between `/+12V_RAW` (Pad 1) and `/+12V_SCREEN` (Pad 2) so `J4` Pin 1 can receive unswitched `+12V` passthrough power when `JP2` is bridged, routed with `>= 1.5 mm` copper on `1 oz` copper and documented in the BOM and hardware docs.

#### Scenario: Normal switched 12V operation with JP2 open
- **WHEN** `JP2` is left open (factory default) and `Q1`/`Q2` load-switch components are populated
- **THEN** `+12V_RAW` does not bypass `Q1`, and `J4` Pin 1 (`+12V_SCREEN`) remains under firmware soft-start and standby control via `D7`/`GPIO 44`

#### Scenario: Always-on 12V passthrough with JP2 bridged
- **WHEN** `JP2` is solder-bridged connecting Pad 1 (`/+12V_RAW`) to Pad 2 (`/+12V_SCREEN`)
- **THEN** `J4` Pin 1 receives direct unswitched `+12V` passthrough power from `J1` Pin 8 regardless of `D7`/`GPIO 44` state or whether `Q1`, `Q2`, `R4`–`R7`, and `C12` are populated

#### Scenario: High-current copper width and documentation compliance
- **WHEN** `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`, `hardware/verify_trace_widths.ps1`, `hardware/BOM.csv`, `docs/hardware_design.md`, and `docs/pinouts.md` are inspected
- **THEN** the `J1.8 -> JP2.1` and `JP2.2 -> J4.1` bypass paths use `>= 1.5 mm` copper width isolated from analog/sensor traces, and `JP2` is clearly labeled on `F.SilkS` and documented with its default-open state and bypass behavior

### Requirement: Silkscreen polarity and directional indicators on polarized capacitors and diodes
The controller carrier PCB (`hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`) and `Project_Footprints.pretty/` SHALL display unambiguous front-silkscreen (`F.SilkS`) polarity indicators on every polarized capacitor (`C5`, `C6`) and cathode indicators on every diode (`D3`), legible after soldering and clear of copper pads.

#### Scenario: Identifying polarity on radial electrolytic bulk capacitors
- **WHEN** `C5` (`+5V_MOTOR` / `GND`) and `C6` (`+5V_LOGIC` / `GND`) on `echelon_ex5s_controller.kicad_pcb` and `Project_Footprints.pretty/CP_Radial_D8.0mm_P3.50mm.kicad_mod` are inspected on `F.SilkS`
- **THEN** each displays a visible `+` polarity indicator on the positive (`Pad 1`) side outside the `8.0 mm` body circle, aligned to the positive net and clear of pads and neighboring footprints

#### Scenario: Identifying cathode orientation on the catch diode
- **WHEN** `D3` (`1N5819`, `D_DO-41_SOD81_P10.16mm_Horizontal`) on `echelon_ex5s_controller.kicad_pcb` and `Project_Footprints.pretty/D_DO-41_SOD81_P10.16mm_Horizontal.kicad_mod` is inspected on `F.SilkS`
- **THEN** the footprint displays a prominent cathode band/bar (`>= 0.25 mm` stroke width) at the cathode (`Pad 1`, `/+12V_SCREEN`) end matching its `180°` rotation and clearance-safe lead lines

#### Scenario: Excluding non-polarized ceramic capacitors
- **WHEN** non-polarized ceramic capacitors (`C7`, `C8`, `C9`, `C12`) on `echelon_ex5s_controller.kicad_pcb` are inspected
- **THEN** no polarity markings are required because they are bidirectional ceramic capacitors

### Requirement: Silkscreen orientation indicators on keyed ICs, transistors, and XH connectors
The controller carrier PCB (`hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`) and `Project_Footprints.pretty/` SHALL display unambiguous front-silkscreen (`F.SilkS`) Pin 1 markers on every IC, module, and transistor (`U1`, `U2`, `Q1`, `Q2`), and locking-tab indicators on the XH-style shrouded connectors (`J1`, `J2`, `J4`, `J5`, and `JST_XH_*`), remaining clear of pads and legible after component installation.

#### Scenario: Identifying Pin 1 and orientation on modules and semiconductors
- **WHEN** `U1` (`Seeed_XIAO_ESP32S3`), `U2` (`Adafruit_TB6612`), `Q1` (`SI4435DDY`, `SOIC-8`), and `Q2` (`BSS138`, `SOT-23`) are inspected on `F.SilkS`
- **THEN** each footprint includes a Pin 1 dot positioned outside the pad/body area near `Pad 1` (and `U1` retains its `USB-C` label on `F.SilkS`)

#### Scenario: Identifying locking-tab orientation on XH-style connectors
- **WHEN** `J1` (`1x09`), `J2` (`1x03`), `J4` (`1x02`), and `J5` (`1x02`) (and `JST_XH_*` library footprints) are inspected on `F.SilkS`
- **THEN** each displays an inward locking-tab bracket on its mating latch wall with no Pin 1 dot required: `J1` twin brackets on local `y = +3.4 mm` (left / inward), `J2` centered bracket on local `y = -2.35 mm` (right / inward, matching `PinHeader_1x03_P2.54mm_Vertical.kicad_mod`), `J4` centered bracket on local `y = -2.35 mm` (top / inward), and `J5` centered bracket on local `y = +3.4 mm` (left / board edge, matching `PinHeader_1x02_P2.54mm_Vertical.kicad_mod`); the non-XH `J3` regulator socket requires neither a dot nor a tab indicator

### Requirement: Non-overlapping front silkscreen text and graphics
All front-silkscreen (`F.SilkS`) reference designators, connector/jumper labels, polarity markings, and component outlines on `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` SHALL NOT overlap each other, maintaining at least the board setup minimum silkscreen clearance (`0.10 mm`) with zero `silk_overlap` DRC violations.

#### Scenario: Verifying zero silkscreen-to-silkscreen overlaps via KiCad DRC
- **WHEN** `kicad-cli pcb drc` is run on `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`
- **THEN** the DRC report contains `0` `silk_overlap` violations across all `F.SilkS` reference designators, `gr_text` labels (`1:VIN 2:GND 3:5V 4:MCU`, `12V BYPASS`, `12V SCR +/-`), and footprint outlines (`BZ1`, `C5`, `C6`, `J3`, `JP2`)

#### Scenario: Verifying silkscreen legibility in top-side 3D render
- **WHEN** `kicad-cli pcb render --side top` is inspected visually
- **THEN** every reference designator (`J3`, `JP2`, `C6`) and functional label (`1:VIN 2:GND 3:5V 4:MCU`, `12V BYPASS`, `12V SCR +/-`) is unobstructed by adjacent silkscreen text or component outlines
