# Hardware Design & 5V Power Stage

This document covers the custom controller electronics, the standalone 4-pin 12V-to-5V synchronous buck breakout board, motor/logic rail isolation, 3-pin regulator fallback bridge, PCB layout rules, and DigiKey-sourced bill of materials. For bike harness connectors and ESP32-C6 GPIO assignments, see [`docs/pinouts.md`](pinouts.md).

## KiCad Projects

KiCad schematics, PCB layouts, and the full CSV bill of materials live under [`hardware/`](../hardware/):

- **Standalone 5V Buck Breakout** ([`hardware/ap63300_breakout/`](../hardware/ap63300_breakout/)): Self-contained, standalone KiCad project implementing the `AP63300QWU-7` 12V→5V (3.8V–32V input, 3A continuous) synchronous buck regulator, reverse-polarity input protection (`D1`), auto-start enable (`R3` + off-header `TP1`/`TP_EN`), and diode-isolated microcontroller power (`D2` + `C10`/`C11`) on a `1×4` `2.54mm` (`0.1"`) header ordered `1=VIN, 2=GND, 3=VOUT, 4=VOUT_MCU`. Pins 1–3 match standard 3-pin 12V-to-5V regulators (`7805` / `R-78` / drop-in bucks) 1:1.
- **Main Controller Carrier** ([`hardware/echelon_ex5s_controller/`](../hardware/echelon_ex5s_controller/)): `70.0 mm × 55.0 mm` drop-in carrier PCB matching the original board outline with four `2.5 mm` non-plated (`NPTH`) mounting holes (`H1`–`H4`) on a `62.0 mm × 48.0 mm` pattern. Integrates the 9-pin bike connector (`J1`), 3-pin encoder header (`J2`), `1×4` `2.54mm` regulator module socket (`J3`) with an open-by-default Pin 3↔Pin 4 solder bridge (`JP1`), 2-pin `2.54mm` JST-compatible switched `12V` screen power output (`J4`) driven by a high-side soft-start P-MOSFET load switch (`Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`) on `D7`/`GPIO 44`, 2-pin frame status LED header (`J5`) with `100 Ω` series resistor (`R8`) on `D1`/`GPIO 2`, carrier-side rail bulk/HF decoupling (`C5`–`C8`), ADC filtering (`C9`), `TB6612FNG` motor driver (`U2`), and `Seeed Studio XIAO ESP32S3` (`U1`, pin-compatible with XIAO ESP32C6).
- **Bill of Materials**: [`hardware/BOM.csv`](../hardware/BOM.csv).

---

## `1×4` Regulator Header Interface (`J1` on Breakout / `J3` on Carrier)

| Pin | Breakout Pin | Carrier Net | Standard 3-Pin Regulator Match | Function |
| :---: | :--- | :--- | :---: | :--- |
| `1` | `VIN` | `+12V_RAW` | Pin 1 (`VIN`) | Raw DC input (`3.8V–32V` on breakout; `+12V` from bike `J1` Pin 8 on carrier). Protected by `D1` on breakout. |
| `2` | `GND` | `GND` | Pin 2 (`GND`) | Common power and logic ground return. |
| `3` | `VOUT` | `+5V_MOTOR` | Pin 3 (`VOUT`) | Unisolated regulated `+5.0V` output (`3A` max). Drives `TB6612FNG` `VM` on the carrier. |
| `4` | `VOUT_MCU` | `+5V_LOGIC` | *(Unpopulated — bridge `JP1`)* | Diode-isolated (`D2`), locally decoupled `~4.6V` output for microcontroller `5V` input (`ESP32-C6`). |

- **Using the 4-Pin AP63300 Breakout (Recommended):** Plug `ap63300_5v_breakout` into carrier socket `J3` (Pins 1–4) and leave **`JP1` OPEN**. `D1` protects the 12V input against reverse polarity, Pin 3 powers the motor driver (`+5V_MOTOR`), and Pin 4 powers the ESP32-C6 (`+5V_LOGIC`, `~4.6V`) isolated from motor current dips.
- **Using a Standard 3-Pin 12V-to-5V Regulator (Fallback):** Plug any standard 3-pin `VIN, GND, VOUT` 5V regulator into `J3` Pins 1–3 (leaving Pin 4 empty) and **solder-bridge `JP1`** on the carrier PCB to tie Pin 3 (`+5V_MOTOR`) to Pin 4 (`+5V_LOGIC`). Note that this fallback omits `D1` reverse-polarity protection and `D2` motor/logic brownout isolation unless built into the chosen 3-pin module (carrier caps `C5`–`C8` still provide local bulk and HF decoupling).

---

## Power Distribution & Split-Rail Isolation

```text
Standalone Breakout (hardware/ap63300_breakout/)
J1-1 (VIN) ──[ D1: 1N5822RLG ]──> +12V_PROT ──┬──[ R3: 100k ]──> EN (TP1 / TP_EN)
                                              ├──[ C1: 10uF 50V ]──> GND
                                              └──> U3 (AP63300QWU-7) ──> [ L1: 6.8uH ] ──> [ C2A || C2B: 44uF ]
                                                                                                  │
                                                                                             +5V_BUCK_MAIN
                                                                                                  │
                                                      ┌───────────────────────────────────────────┴────────────────────────────────┐
                                                      ▼ (J1-3: VOUT, 5.0V)                                                         ▼
                                                Carrier J3-3                                                                [ D2: 1N5819-E3/54 ]
                                                      │                                                                            │
                                              +5V_MOTOR ──┬──[ JP1: Open (Bridge ONLY for 3-Pin Reg) ]──┬── +5V_LOGIC (~4.6V) <──[ C10: 22uF || C11: 100nF ]
                                                          │                                             │                     (J1-4: VOUT_MCU -> Carrier J3-4)
                                             [ C5: 470uF || C7: 100nF ]                    [ C6: 470uF || C8: 100nF ]
                                                          │                                             │
                                                          ▼                                             ▼
                                                U2: TB6612FNG (VM)                            U1: ESP32-C6 (5V Pin)
```

- **12V Input Protection (`D1`, on Breakout):** `+12V_RAW` on Pin 1 passes through series Schottky diode `D1` (`1N5822RLG`, 40V / 3A) to form `+12V_PROT`, preventing reverse-polarity damage during both standalone breadboard use and carrier installation.
- **Motor Power Branch (`VOUT` / `+5V_MOTOR`):** Connected directly to `+5V_BUCK_MAIN` (no isolation diode drop) on Pin 3, with carrier-side local bulk (`C5`: `470µF` 25V low-ESR) and high-frequency (`C7`: `100nF` 50V X7R) decoupling adjacent to `U2` (`TB6612FNG` `VM`).
- **Logic Power Branch (`VOUT_MCU` / `+5V_LOGIC`):** Isolated from motor current transients and voltage dips via Schottky diode `D2` (`1N5819-E3/54`, 40V / 1A) with compact local SMD decoupling (`C10`: `22µF` 16V, `C11`: `100nF` 50V) on the breakout feeding Pin 4, plus carrier-side bulk (`C6`: `470µF` 25V low-ESR) and HF (`C8`: `100nF` 50V X7R) decoupling adjacent to `U1` (`ESP32-C6-DevKitC-1` `5V`). Because of the `1N5819` forward drop, `U1` receives `~4.6V` at its `5V` input pin—comfortably within its onboard `3.3V` LDO dropout margin—while preventing motor startup/stall dips from discharging `C6` and browning out the MCU.
- **ADC Filtering & Standby Control (on Carrier):** `C9` (`100nF` 50V X7R) low-pass filters `POT_WIPER` (`GPIO 2`) to `GND`, and `GPIO 7` (`PIN_STBY`) wires directly to `U2` `STBY` so firmware holds the H-bridge in hardware standby when idle.

---

## 5V Synchronous Buck Regulator (`U3: AP63300QWU-7`)

The `AP63300QWU-7` (TSOT-23-6, 3.8V–32V input, 3A continuous output, 500 kHz PFM/PWM) is paired with 50V-rated input passives (`C1`, `C3`, `C4`) so the standalone breakout remains reusable up to `32V` input and targets `90%+` efficiency.

| Pin | Name | Connection |
| :---: | :--- | :--- |
| `1` | `FB` | Junction of `R1` (`158kΩ` 1% to `VOUT`), `R2` (`30.1kΩ` 1% to `GND`), and `C4` (`47pF` 50V C0G across `R1`). Target output: $V_{\text{OUT}} = 0.8\text{ V} \times (1 + 158\text{ k}\Omega / 30.1\text{ k}\Omega) = 4.999\text{ V}$. |
| `2` | `EN` | Precision enable (35V-rated, 1.18V rising threshold). Pulled up to `+12V_PROT` via `R3` (`100kΩ`) for automatic startup and exposed off-header on test pad `TP1` (`TP_EN`) for optional external enable/shutdown control. |
| `3` | `VIN` | `+12V_PROT` bypassed by `C1` (`10µF` 50V X7R, 1210). |
| `4` | `GND` | Direct connection to solid `B.Cu` ground plane via immediate stitching vias. |
| `5` | `SW` | Switching node to `L1` (`6.8µH` shielded inductor) Pin 1 and `C3` (`100nF` 50V) Pin 2. |
| `6` | `BST` | High-side gate drive bootstrap to `C3` (`100nF` 50V) Pin 1. |

---

## Switched 12V Screen Power Stage (`J4`, `JP2`, `Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`)

The main controller carrier breaks out a switchable `12V` display passthrough on **`J4`** (`1×2`, `2.54mm` pitch vertical JST-compatible header: `Pin 1 = +12V_SCREEN`, `Pin 2 = GND`, up to `3A` continuous) controlled by **`D7`/`GPIO 44`** (`SCREEN_PWR_PIN`). An open-by-default 2-pad solder bridge (**`JP2`**) sits in parallel with `Q1` so builders can bypass the switching stage if switched display power is not needed.

```text
                       +12V_RAW (from J1 Pin 8, >= 1.5mm copper pour)
                          |
              +-----------+--------------------+------------------------+
              |                                |                        |
          [ R4: 100k ]                       [ S ] (Pins 1-3)           |
              |                                |                [ JP2: Open (DNP) ]
              +----[ C12: 100nF 50V ]----------+  Q1: SI4435DDY   (Bridge to bypass
              |                                |      (SO-8)       switching stage)
              +----[ G ] (Pin 4)---------------+                        |
              |                                |                        |
         [ R5: 22k ]                         [ D ] (Pins 5-8)           |
              |                                |                        |
              |                                +-------+----------------+---> +12V_SCREEN (>= 1.5mm pour)
            [ D ]                                      |             |
D7/GPIO 44 --[ R6: 1k ]--[ G ] Q2: BSS138-7-F      [ D3: 1N5819 ]    +--> J4 Pin 1 (+12V_SCREEN)
      |                  [ S ] (SOT-23-3)            (cathode up)         J4 Pin 2 (GND)
  [ R7: 100k ]             |                           |
      |                    |                           |
     GND                  GND                         GND
```

- **Bypass Option (`JP2`, open by default):**
  - **Switched build (`JP2` OPEN — default):** Populate `Q1`, `Q2`, `R4`–`R7`, `C12`, and `D3`. `D7`/`GPIO 44` controls display power with boot-off safety and soft-start inrush limiting.
  - **Always-on / bypassed build (`JP2` BRIDGED):** Solder-bridge `JP2` (`+12V_RAW` ↔ `+12V_SCREEN`). Switching stage parts (`Q1`, `Q2`, `R4`–`R7`, `C12`, and optionally `D3`) may be left unpopulated (**DNP**) to reduce assembly complexity and BOM cost. Note that bypassing `Q1` removes soft-start inrush limiting, and `D7`/`GPIO 44` (`SCREEN_PWR_PIN`) has no effect on display power (`D3` may still be populated if the display harness exhibits inductive turn-off transients).

- **High-Side Solid-Ground Switching (`Q1`, `Q2`):** Switching the high-side `+12V` rail with `Q1` (`SI4435DDY-T1-GE3`, alt `FDS6679AZ`) keeps display `GND` (`J4` Pin 2) solidly tied to the carrier ground plane at all times. At `3A` continuous load, conduction loss is $P = 3^2 \times 0.024\text{ }\Omega = 0.22\text{ W}$ (cool to the touch on SO-8 with no heatsink).
- **Gate Divider & Soft-Start Inrush Limiting (`R4`, `R5`, `C12`):** When `Q2` (`BSS138-7-F`, logic-level `V_GS(th) <= 1.5V`) pulls `R5` to `GND`, `R4`/`R5` (`100kΩ`/`22kΩ`) drive `Q1` to $V_{GS} \approx -9.84\text{ V}$ (well inside `±20V` absolute max). Capacitor `C12` (`100nF` 50V X7R across `Q1` S–G) forms an RC ramp ($\tau_{\text{on}} = (R_4 \parallel R_5) \cdot C_{12} \approx 1.8\text{ ms}$, producing a `~2–5 ms` output rise) that limits capacitive tablet inrush so `+12V_RAW` does not sag and brown out the MCU.
- **Boot-Off Fail-Safe (`R6`, `R7`):** While `ESP32-C6` resets (`GPIO 18` high-impedance), `R7` (`100kΩ`) pulls `Q2`'s gate to `GND` and `R4` holds `Q1` off (`V_GS = 0V`), keeping `+12V_SCREEN` deterministically OFF until firmware initializes `ScreenPower::begin()`.
- **Inductive Turn-Off Clamping (`D3`):** Schottky catch diode `D3` (`1N5819-E3/54`, cathode to `+12V_SCREEN`, anode to `GND`) clamps negative inductive voltage undershoot when switching off a long display harness.
- **Extended Standby Timeout (`ScreenPower`):** Firmware energizes `GPIO 18` (`HIGH`) at boot and cuts `+12V_SCREEN` (`LOW`) after `600000 ms` (**10 minutes** default, configurable in `ScreenPowerConfig`; `0` = always on), independent of `FrameLed`'s shorter `60 s` dim-breathing standby so brief mid-ride pauses do not reboot the display. Any activity trigger (crank cadence `rpm > 0`, rotary encoder turn, BLE connect/disconnect, BLE target resistance command, active Echelon workout streaming, Echelon `0x71` LED command, serial manual override, or active Wi-Fi OTA) immediately wakes the screen and resets the timeout.

> [!CAUTION]
> **Verify `12V` Input & Output Polarity Before First Power-Up:** Reverse-polarity protection diode `D1` resides on the standalone `ap63300_5v_breakout`, not upstream of `+12V_RAW` on the carrier PCB. Applying reversed `12V` at `J1` Pin 8 will forward-bias `Q1`'s intrinsic body diode onto `J4` Pin 1. Confirm `+12V` (`J4` Pin 1) and `GND` (`J4` Pin 2) silkscreen markings with a multimeter before connecting the bike's display.

---

## PCB Layout & Noise Isolation Constraints

Both `ap63300_5v_breakout.kicad_pcb` and `echelon_ex5s_controller.kicad_pcb` enforce:

1. **Hot-Loop Minimization (Breakout):** `C1` (`10µF` 50V) placed within `< 2mm` of `U3` Pin 3 (`VIN`) and Pin 4 (`GND`).
2. **Ground Plane Integrity (Both Boards):** Uninterrupted bottom-layer (`B.Cu`) solid ground pour with multiple GND stitching vias adjacent to `U3` Pin 4 and `C1`/`C2A`/`C2B`/`C10`/`C11` ground pads on the breakout, plus stitching vias and wide `B.Cu` ground return between `J1` Pin 9, `J4` Pin 2, `D3`, `Q2`, and `R7` on the carrier.
3. **3A Current Handling & EMI Control:** Wide copper pours/traces (`≥ 1.5mm` width on `1 oz` copper) for `VIN`, `+12V_PROT`, `SW`, `VOUT`, `+5V_MOTOR`, and both the carrier's `+12V_RAW → Q1 → +12V_SCREEN → J4` switched path and the `+12V_RAW → JP2 → +12V_SCREEN → J4` bypass path (with `1.0 mm` in-pad tie stubs strictly inside `JP2`'s `1.0 × 1.5 mm` pads to preserve the `0.30 mm` inter-pad gap), while keeping the `SW` node area compact to minimize radiated EMI.
4. **Analog & Sensor Isolation (Carrier):** `POT_WIPER` (`GPIO 2`), `ENC_A`/`ENC_B` (`GPIO 6`/`GPIO 5`), and `CADENCE` (`GPIO 4`) routed away from the regulator module socket (`J3`), the switched `12V` power zone (`Q1`, `Q2`, `J4`), and high-current `+12V_RAW`/`+12V_SCREEN`/`+5V_MOTOR` paths to prevent inductive coupling into 12-bit ADC readings and interrupt inputs.

---

## Bill of Materials (DigiKey Sourcing)

Full CSV: [`hardware/BOM.csv`](../hardware/BOM.csv) · DigiKey myLists: [Main Controller Carrier](https://www.digikey.com/en/mylists/list/6MIOJFR73R) | [5V Buck Breakout](https://www.digikey.com/en/mylists/list/4CV9VS3PEO).

### Standalone 4-Pin 5V Buck Breakout (`hardware/ap63300_breakout/`)

- **DigiKey myList:** <https://www.digikey.com/en/mylists/list/4CV9VS3PEO>
- **DigiKey Upload CSV:** [`hardware/ap63300_breakout/BOM_digikey.csv`](../hardware/ap63300_breakout/BOM_digikey.csv)

| RefDes | Component | MPN | Package | Specs / Role | Qty |
| :--- | :--- | :--- | :--- | :--- | :---: |
| `U3` | Synchronous Buck IC | `AP63301QWU-7` | TSOT-23-6 | 3.8V–32V In, 5.0V Out, 3A Max, 500kHz, FPWM | 1 |
| `L1` | Shielded Power Inductor | `SRR1260-6R8Y` (alt: `SPM6545VT-6R8M-D`) | SMD | 6.8µH, 6.3A Isat, 18mΩ DCR | 1 |
| `C1` | Input Bulk Capacitor | `CC1210KKX7R9BB106` | 1210 | 10µF, 50V, X7R (derated for full 32V reuse) | 1 |
| `C2A, C2B` | Output Bulk Capacitors | `GRM319R61C226ME15D` | 1206 | 22µF, 16V, X5R (parallel = 44µF nominal on `VOUT`) | 2 |
| `C3` | Bootstrap Capacitor | Generic MLCC (Yageo/KEMET) | 0805 | 100nF (0.1µF), 50V, X7R (`BST` to `SW`) | 1 |
| `C4` | Feedforward Capacitor | `C0805C470J5GACTU` | 0805 | 47pF, 50V, C0G/NP0 (parallel with `R1`) | 1 |
| `R1` | Feedback Top Resistor | Generic Thick/Thin Film | 0805 | 158kΩ, 1% (`VOUT` to `FB`) | 1 |
| `R2` | Feedback Bottom Resistor | Generic Thick/Thin Film | 0805 | 30.1kΩ, 1% (`FB` to `GND`) | 1 |
| `R3` | Enable Pull-Up Resistor | Generic Thick/Thin Film | 0805 | 100kΩ, 1% (`+12V_PROT` to `EN` auto-start) | 1 |
| `D1` | Reverse-Polarity Input Diode | `1N5822RLG` (onsemi) | DO-201AD (TH) | 40V, 3A Schottky on Pin 1 `VIN` → `+12V_PROT` | 1 |
| `D2` | Logic Rail Isolation Diode | `1N5819-E3/54` (Vishay) | DO-41 (TH) | 40V, 1A Schottky isolating Pin 4 `VOUT_MCU` (`~4.6V`) | 1 |
| `C10` | MCU Rail Local Bulk Cap | `GRM319R61C226ME15D` | 1206 | 22µF, 16V, X5R (local `VOUT_MCU` decoupling) | 1 |
| `C11` | MCU Rail Local HF Bypass Cap | Generic MLCC (Yageo/KEMET) | 0805 | 100nF, 50V, X7R (local `VOUT_MCU` HF bypass) | 1 |
| `J1` | 4-Pin Breakout Header | Generic 1×4 2.54mm Header | PinHeader 1×04 | `1=VIN, 2=GND, 3=VOUT, 4=VOUT_MCU` | 1 |
| `TP1` (`TP_EN`) | Enable Test Pad | PCB Copper Pad (DNP) | Pad 1.5mm | Off-header `EN` test pad for optional external control | 1 |

### Main Controller Carrier (`hardware/echelon_ex5s_controller/`)

- **DigiKey myList:** <https://www.digikey.com/en/mylists/list/6MIOJFR73R>
- **DigiKey Upload CSV:** [`hardware/echelon_ex5s_controller/BOM_digikey.csv`](../hardware/echelon_ex5s_controller/BOM_digikey.csv)

| RefDes | Component | MPN | Package | Specs / Role | Qty |
| :--- | :--- | :--- | :--- | :--- | :---: |
| `U1` | Microcontroller Dev Board | `113991114` (`Seeed Studio XIAO ESP32S3`) | Module (`21×17.8mm`) | ESP32-S3 MCU (8MB Flash, 8MB PSRAM, USB-C, U.FL antenna) powered via `+5V_LOGIC` (`~4.6V` on `5V` pin) | 1 |
| `U2` | Motor H-Bridge Driver | `TB6612FNG` | Module | Dual H-bridge (`VM` on `+5V_MOTOR`, `STBY` wired to `D10` / `GPIO 9`) | 1 |
| `J1` | 9-Pin Bike Header | Generic 1×9 2.54mm Header | PinHeader 1×09 | Bike harness (Pin 8 `+12V_RAW`, Pin 9 `GND`) | 1 |
| `J2` | 3-Pin Encoder Header | Generic 1×3 2.54mm Header | PinHeader 1×03 | Quadrature encoder (`ENC_A`, `ENC_B`, `GND`) | 1 |
| `J3` | 4-Pin Regulator Socket | Generic 1×4 2.54mm Socket | PinHeader 1×04 | Accepts 4-pin breakout (`JP1` open) or 3-pin regulator on Pins 1–3 (`JP1` bridged) | 1 |
| `JP1` | 3-Pin Fallback Bridge | PCB Solder Jumper (Open, DNP) | SolderJumper 2-Pad | Bridge Pin 3 (`+5V_MOTOR`) ↔ Pin 4 (`+5V_LOGIC`) ONLY for 3-pin regulators | 1 |
| `C5, C6` | Local Rail Bulk Capacitors | `EEU-FK1E471` (Panasonic) | Radial TH (8×15mm) | 470µF, 25V Low-ESR (`C5` at TB6612 `VM`, `C6` at ESP32 `5V`) | 2 |
| `C7, C8, C9` | High-Freq Decoupling Caps | `K104K15X7RF53L2` (`BC3324-ND`) | Radial TH (2.5mm LS) | 100nF, 50V, X7R (`C7` `VM`, `C8` ESP32 `5V`, `C9` `POT_WIPER` ADC) | 3 |
| `J4` | 2-Pin Switched 12V Screen Header | Generic 1×2 2.54mm JST-Compatible Header | PinHeader 1×02 | Switched 12V display passthrough (`1=+12V_SCREEN`, `2=GND`; up to 3A) | 1 |
| `JP2` | 12V Switch Bypass Bridge | PCB Solder Jumper (Open, DNP) | SolderJumper 2-Pad | Bridge `+12V_RAW` ↔ `+12V_SCREEN` to bypass `Q1` (allows `Q1`/`Q2`/`R4`–`R7`/`C12`/`D3` DNP) | 1 |
| `Q1` | High-Side P-Channel MOSFET | `SI4435DDY-T1-GE3` (alt: `FDS6679AZ`) | SO-8 (8-SOIC) | -30V, -11.4A ($T_C$), $V_{GS(\max)}=\pm 20\text{ V}$, $\le 24\text{ m}\Omega$ @ -10V | 1 |
| `Q2` | Low-Side N-Channel Gate Driver | `BSS138LT1G` (onsemi) | SOT-23-3 | 50V, 200mA, $V_{GS(\text{th})} \le 1.5\text{ V}$ (3.3V `D7`/`GPIO 44` level shifter) | 1 |
| `R4, R7` | Pull-Up / Boot-Off Pull-Down Resistors | `CRCW0805100KFKEA` | 0805 | 100kΩ, 1% (`R4`: `Q1` gate pull-up; `R7`: `Q2` boot-off pull-down) | 2 |
| `R5` | Gate Drive / Divider Resistor | `RC0805FR-0722KL` | 0805 | 22kΩ, 1% (`Q1` gate to `Q2` drain; sets $V_{GS} \approx -9.8\text{ V}$ & soft-start RC) | 1 |
| `R6` | MCU Series Gate Resistor | `RC0805FR-071KL` | 0805 | 1kΩ, 1% (`D7`/`GPIO 44` to `Q2` gate series protection/damping) | 1 |
| `C12` | Soft-Start Capacitor | `CC0805KRX7R9BB104` | 0805 | 100nF, 50V, X7R (across `Q1` S–G; ~2–5ms inrush ramp) | 1 |
| `D3` | Inductive Turn-Off Catch Diode | `1N5819-E3/54` (Vishay) | DO-41 (TH) | 40V, 1A Schottky (cathode to `+12V_SCREEN`, anode to `GND`) | 1 |
| `J5` | 2-Pin Frame LED Header | Generic 1×2 2.54mm Header | PinHeader 1×02 | Frame status LED (Pin 1 `GND`, Pin 2 Anode via `R8`) | 1 |
| `R8` | Frame LED Series Resistor | `CFR-25JB-52-100R` (Generic 1/4W) | Axial TH (DIN0207) | `100 Ω`, 1/4W, 5% series current-limiting resistor (`D1`/`GPIO 2` → `J5` Pin 2) | 1 |
| `BZ1` | Passive Piezo Buzzer | `PS1240P02BT` (TDK) | Radial TH (`12.2mm`, `P5.0mm`) | 4kHz passive piezo transducer for boot/wake chimes (`+` via `R9`, `-` to `GND`) | 1 |
| `R9` | Piezo Series Resistor | `CRCW0805100RFKEA` | 0805 | `100 Ω`, 1% series current-limiting resistor (`D6`/`GPIO 43` → `BZ1` Pin 1) | 1 |
