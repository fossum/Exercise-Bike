# Proposal

## Why

The exercise bike supplies a 12V DC rail from its power brick (9-pin bike connector Pin 8 `+12V DC` / Pin 9 `12V GND`), while the controller's `ESP32-C6-DevKitC-1` and `TB6612FNG` resistance motor H-bridge require a regulated 5V supply with high efficiency, sufficient current headroom (3A continuous), and electrical isolation so motor switching transients and voltage dips do not brown out the microcontroller or corrupt 12-bit potentiometer ADC readings. Designing a discrete, high-efficiency 12V-to-5V synchronous buck power stage now establishes the electrical specification, component selection, rail-isolation topology, and PCB layout constraints ahead of creating the initial controller PCB and reusable breadboard breakout.

## What Changes

- Define a 12V-to-5V synchronous buck regulator stage built around the Diodes Inc. `AP63300QWU-7` (TSOT-23-6, 3.8V–32V input, 3A continuous output, 500 kHz PFM/PWM) with 50V-rated input passives so the sub-circuit supports up to 32V input reuse and achieves 90%+ target efficiency.
- Add input reverse-polarity protection (`D1`: `1N5822RLG` 40V/3A Schottky diode) on the `+12V` input rail producing `+12V_PROT`.
- Split the regulated `+5V_BUCK_MAIN` output into two isolated branches:
  - `+5V_MOTOR` (unfiltered by an isolation diode) feeding `TB6612FNG` `VM` with local bulk (`C5`: 470µF/25V low-ESR) and high-frequency (`C7`: 100nF/50V) decoupling.
  - `+5V_LOGIC` (`+5V_ESP32`, ~4.6V after Schottky drop) isolated through `D2` (`1N5819-E3/54` 40V/1A Schottky diode) feeding `ESP32-C6-DevKitC-1` `5V` with local bulk (`C6`: 470µF/25V low-ESR) and high-frequency (`C8`: 100nF/50V) decoupling, plus `C9` (100nF) ADC filtering on `POT_WIPER` (`GPIO 2`).
- Specify a standalone reusable KiCad 7/8 breakout board (`/hardware/ap63300_breakout/`) exposing `VIN`, `GND`, `EN`, and `VOUT` on a 1x4 2.54mm (0.1") header for breadboard prototyping and cross-project reuse.
- Define schematic integration requirements (including wiring `GPIO 7` / `PIN_STBY` directly to `TB6612FNG` `STBY`) and PCB layout constraints (hot-loop minimization, solid bottom ground plane with stitching vias, 3A copper pours, and ADC/sensor noise isolation) for the future main controller PCB (`echelon_ex5s_controller`).
- Document the DigiKey-sourced BOM and split-rail architecture in repository documentation (`README.md` / `BOM.csv` / `docs/pinouts.md`) when hardware files are authored.
- Note: Physical PCB fabrication, hardware bench verification, and firmware implementation are out of scope for this design phase because the initial controller PCB has not yet been created.

## Capabilities

### New Capabilities
- `power-regulation`: 12V-to-5V synchronous buck conversion (`AP63300QWU-7`), reverse-polarity input protection, split-rail motor/logic isolation (`+5V_MOTOR` vs. diode-isolated `+5V_LOGIC`), standalone breakout interface, and PCB layout/noise-isolation constraints for the exercise bike controller hardware.

### Modified Capabilities
<!-- No existing firmware capabilities have requirement changes. -->

## Impact

- **Hardware / KiCad (Future Creation)**:
  - New standalone breakout project under `hardware/ap63300_breakout/` (`ap63300_5v_breakout.kicad_pro`, `.kicad_sch`, `.kicad_pcb`).
  - Initial main controller schematic and PCB (`echelon_ex5s_controller.kicad_sch`, `.kicad_pcb`) will incorporate this power stage directly (or via an optional 4-pin breakout socket footprint) once created.
- **Documentation**:
  - Future updates to `README.md`, `docs/pinouts.md`, and a hardware `BOM.csv` recording DigiKey MPNs and the split-rail power tree.
- **Firmware**:
  - No firmware code changes required; existing `include/pins.h` already defines `PIN_STBY = GPIO 7` and `POT_PIN = GPIO 2`, and `motor-driver` already drives `PIN_STBY` `LOW` when idle and `HIGH` when running.
- **Verification**:
  - Hardware build/bring-up verification is intentionally deferred until the initial PCB and breakout boards are created.
