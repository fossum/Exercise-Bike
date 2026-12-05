# Hardware Design & 5V Power Stage

This document covers the custom controller electronics, 12V-to-5V synchronous buck regulator, motor/logic rail isolation, PCB layout rules, and DigiKey-sourced bill of materials. For bike harness connectors and ESP32-C6 GPIO assignments, see [`docs/pinouts.md`](pinouts.md).

## KiCad Projects

KiCad 7/8 schematics, PCB layouts, and the full CSV bill of materials live under [`hardware/`](../hardware/):

- **Standalone 5V Buck Breakout** ([`hardware/ap63300_breakout/`](../hardware/ap63300_breakout/)): Reusable `AP63300QWU-7` 12V→5V (3.8V–32V input, 3A continuous) synchronous buck module broken out to a `1×4` `2.54mm` (`0.1"`) header (`VIN`, `GND`, `EN`, `VOUT`) for breadboard prototyping and cross-project reuse.
- **Main Controller** ([`hardware/echelon_ex5s_controller/`](../hardware/echelon_ex5s_controller/)): Integrates the bike 9-pin connector (`J1`), 3-pin encoder header (`J2`), input reverse-polarity protection (`D1`), discrete `AP63300QWU-7` 5V power stage (`U3`), split-rail motor/logic isolation (`D2`, `C5`–`C8`), ADC filtering (`C9`), `TB6612FNG` motor driver (`U2`), and `ESP32-C6-DevKitC-1` (`U1`).
- **Bill of Materials**: [`hardware/BOM.csv`](../hardware/BOM.csv).

---

## Power Distribution & Split-Rail Isolation

```text
J1 Pin 8 (+12V_RAW) ──[ D1: 1N5822RLG ]──> +12V_PROT ──> [ C1: 10uF 50V ] ──> U3 (AP63300QWU-7)
                                                                                     │
                                                                              [ L1: 6.8uH ]
                                                                                     │
                                                                            [ C2A || C2B: 44uF ]
                                                                                     │
                                                                               +5V_BUCK_MAIN
                                                                                     │
                    ┌────────────────────────────────────────────────────────────────┴────────────────────────────────────────────────────────────────┐
                    ▼ (+5V_MOTOR — Unfiltered by Diode)                                                                                               ▼ (+5V_LOGIC — Diode Isolated)
       [ C5: 470uF ] || [ C7: 100nF ]                                                                                                          [ D2: 1N5819-E3/54 ]
                    │                                                                                                                                 │
                    ▼                                                                                                                                 ▼
            U2: TB6612FNG (VM)                                                                                                                 +5V_ESP32 (~4.6V)
                                                                                                                                                      │
                                                                                                                                         [ C6: 470uF ] || [ C8: 100nF ]
                                                                                                                                                      │
                                                                                                                                                      ▼
                                                                                                                                         U1: ESP32-C6 (5V Pin)
```

- **12V Input Protection (`D1`):** `+12V DC` from the 9-pin bike connector (Pin 8) passes through series Schottky diode `D1` (`1N5822RLG`, 40V / 3A) to form `+12V_PROT`, preventing reverse-polarity damage to `U3` and downstream rails.
- **Motor Power Branch (`+5V_MOTOR`):** Connected directly to `+5V_BUCK_MAIN` (no isolation diode drop) with local bulk (`C5`: `470µF` 25V low-ESR) and high-frequency (`C7`: `100nF` 50V X7R) decoupling adjacent to `U2` (`TB6612FNG` `VM`).
- **Logic Power Branch (`+5V_LOGIC` / `+5V_ESP32`):** Isolated from motor current transients and voltage dips via Schottky diode `D2` (`1N5819-E3/54`, 40V / 1A) with local bulk (`C6`: `470µF` 25V low-ESR) and high-frequency (`C8`: `100nF` 50V X7R) decoupling adjacent to `U1` (`ESP32-C6-DevKitC-1` `5V`). Because of the `1N5819` forward drop, `U1` receives `~4.6V` at its `5V` input pin—well within the onboard `3.3V` LDO dropout margin—while preventing motor startup/stall dips from discharging `C6` and browning out the MCU.
- **ADC Filtering & Standby Control:** `C9` (`100nF` 50V X7R) low-pass filters `POT_WIPER` (`GPIO 2`) to `GND`, and `GPIO 7` (`PIN_STBY`) wires directly to `U2` `STBY` so firmware holds the H-bridge in hardware standby when idle.

---

## 5V Synchronous Buck Regulator (`U3: AP63300QWU-7`)

The `AP63300QWU-7` (TSOT-23-6, 3.8V–32V input, 3A continuous output, 500 kHz PFM/PWM) is paired with 50V-rated input passives (`C1`, `C3`, `C4`) so the sub-circuit remains reusable up to `32V` input and targets `90%+` efficiency.

| Pin | Name | Connection |
| :---: | :--- | :--- |
| `1` | `FB` | Junction of `R1` (`158kΩ` 1% to `+5V_BUCK_MAIN`), `R2` (`30.1kΩ` 1% to `GND`), and `C4` (`47pF` 50V C0G across `R1`). Target output: $V_{\text{OUT}} = 0.8\text{ V} \times (1 + 158\text{ k}\Omega / 30.1\text{ k}\Omega) = 4.999\text{ V}$. |
| `2` | `EN` | Precision enable (35V-rated, 1.18V rising threshold). Tied to `+12V_PROT` via `R3` (`100kΩ`) on the main controller for automatic startup; broken out to the `1×4` header on the standalone breakout (leave floating for auto-start). |
| `3` | `VIN` | `+12V_PROT` bypassed by `C1` (`10µF` 50V X7R, 1210). |
| `4` | `GND` | Direct connection to solid `B.Cu` ground plane via immediate stitching vias. |
| `5` | `SW` | Switching node to `L1` (`6.8µH` shielded inductor) Pin 1 and `C3` (`100nF` 50V) Pin 2. |
| `6` | `BST` | High-side gate drive bootstrap to `C3` (`100nF` 50V) Pin 1. |

---

## PCB Layout & Noise Isolation Constraints

Both `ap63300_5v_breakout.kicad_pcb` and `echelon_ex5s_controller.kicad_pcb` enforce:

1. **Hot-Loop Minimization:** `C1` (`10µF` 50V) placed within `< 2mm` of `U3` Pin 3 (`VIN`) and Pin 4 (`GND`).
2. **Ground Plane Integrity:** Uninterrupted bottom-layer (`B.Cu`) solid ground pour with multiple GND stitching vias adjacent to `U3` Pin 4 and `C1`/`C2A`/`C2B` ground pads.
3. **3A Current Handling & EMI Control:** Wide copper pours/traces (`≥ 1.5mm` width on `1 oz` copper) for `VIN`/`+12V_PROT`, `SW`, `+5V_BUCK_MAIN`, and `+5V_MOTOR`, while keeping the `SW` node area compact to minimize radiated EMI.
4. **Analog & Sensor Isolation:** `POT_WIPER` (`GPIO 2`), `ENC_A`/`ENC_B` (`GPIO 6`/`GPIO 5`), and `CADENCE` (`GPIO 4`) routed away from `L1` and the `SW` switching node to prevent inductive coupling into 12-bit ADC readings and interrupt inputs.

---

## Bill of Materials (DigiKey Sourcing)

Full CSV: [`hardware/BOM.csv`](../hardware/BOM.csv).

### 5V Synchronous Buck Regulator Stage (`U3`)

| RefDes | Component | MPN | Package | Specs / Role | Qty |
| :--- | :--- | :--- | :--- | :--- | :---: |
| `U3` | Synchronous Buck IC | `AP63300QWU-7` | TSOT-23-6 | 3.8V–32V In, 5.0V Out, 3A Max, 500kHz, PFM/PWM | 1 |
| `L1` | Shielded Power Inductor | `SRR1260-6R8Y` (alt: `SPM6545VT-6R8M-D`) | SMD | 6.8µH, 6.3A Isat, 18mΩ DCR | 1 |
| `C1` | Input Bulk Capacitor | `1210B106M500CT` | 1210 | 10µF, 50V, X7R (derated for full 32V reuse) | 1 |
| `C2A, C2B` | Output Bulk Capacitors | `GRM319R61C226ME15D` | 1206 | 22µF, 16V, X5R (parallel = 44µF nominal) | 2 |
| `C3` | Bootstrap Capacitor | Generic MLCC (Yageo/KEMET) | 0805 | 100nF (0.1µF), 50V, X7R (`BST` to `SW`) | 1 |
| `C4` | Feedforward Capacitor | `C0805C470J5GACTU` | 0805 | 47pF, 50V, C0G/NP0 (parallel with `R1`) | 1 |
| `R1` | Feedback Top Resistor | Generic Thick/Thin Film | 0805 | 158kΩ, 1% (`+5V_BUCK_MAIN` to `FB`) | 1 |
| `R2` | Feedback Bottom Resistor | Generic Thick/Thin Film | 0805 | 30.1kΩ, 1% (`FB` to `GND`) | 1 |
| `R3` | Enable Pull-Up Resistor | Generic Thick/Thin Film | 0805 | 100kΩ, 1% (`+12V_PROT` to `EN`, main PCB) | 1 |

### Rail Isolation & Transient Suppression

| RefDes | Component | MPN | Package | Specs / Role | Qty |
| :--- | :--- | :--- | :--- | :--- | :---: |
| `D1` | Reverse-Polarity Input Diode | `1N5822RLG` (onsemi) | DO-201AD (TH) | 40V, 3A Schottky on `+12V` input from `J1` Pin 8 | 1 |
| `D2` | Logic Rail Isolation Diode | `1N5819-E3/54` (Vishay) | DO-41 (TH) | 40V, 1A Schottky isolating ESP32 `5V` from motor dips | 1 |
| `C5, C6` | Local Rail Bulk Capacitors | `EEU-FK1E471` (Panasonic) | Radial TH (8×15mm) | 470µF, 25V Low-ESR (`C5` at TB6612 `VM`, `C6` at ESP32 `5V`) | 2 |
| `C7, C8, C9` | High-Freq Decoupling Caps | `K104K15X7RF53L2` (`BC3324-ND`) | Radial TH (2.5mm LS) | 100nF, 50V, X7R (`VM`, ESP32 `5V`, and `POT_WIPER` ADC) | 3 |
