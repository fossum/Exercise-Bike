# Manufacturing & Assembly Test Guide

This document defines the staged manufacturing, assembly, and end-of-line (EOL) verification procedures for the two Exercise-Bike PCBs under [`hardware/`](../hardware/):

- **Board A — Standalone 4-Pin 5V Buck Breakout** ([`hardware/ap63300_breakout/`](../hardware/ap63300_breakout/)): Mixed SMD + through-hole (`AP63301QWU-7` buck regulator, `D1` reverse-polarity diode, `D2` logic-rail isolation diode, `J1` `1×4` header).
- **Board B — Main Controller Carrier** ([`hardware/echelon_ex5s_controller/`](../hardware/echelon_ex5s_controller/)): `70.0 mm × 55.0 mm` mixed SMD + through-hole (`Seeed Studio XIAO ESP32S3` `U1`, `TB6612FNG` `U2`, switched `12 V` screen power stage `Q1`/`Q2`/`R4`–`R7`/`C12`/`D3`, `J1`–`J5`, `BZ1`, `R8`, `R9`).

All net names, connector pinouts, GPIO assignments, and BOM references match [`docs/pinouts.md`](pinouts.md), [`docs/hardware_design.md`](hardware_design.md), [`hardware/BOM.csv`](../hardware/BOM.csv), and [`include/pins.h`](../include/pins.h).

> [!CAUTION]
> **Power & Polarity Safety Rules:**
> - Never connect the bike harness (`J1`, `J2`, `J4`, `J5`) or apply unlimited power until unpowered short checks pass and regulated rail voltages are verified on a current-limited bench supply.
> - **Verify `12 V` polarity before powering the carrier:** Reverse-polarity protection diode `D1` is on the standalone breakout, **not** upstream of `+12V_RAW` on the carrier PCB. Reversed `12 V` at carrier `J1` Pin 8 will forward-bias `Q1`'s intrinsic body diode onto `J4` Pin 1 (`+12V_SCREEN`).
> - **Verify `J1` Pin 5 (`+3V3`) is `3.20 V–3.40 V`, never `5 V`**, before connecting the bike potentiometer.

---

## Test Flow Overview

| Stage | Name | Board A (Buck Breakout) | Board B (Carrier PCB) | Goal |
| --- | --- | :---: | :---: | --- |
| **Stage 0** | Bare-Board Incoming Inspection & Continuity | **Yes** | **Yes** | Catch fabrication defects and dead shorts before reflow or soldering. |
| **Stage 1** | Post-Reflow / Pre-Through-Hole SMD Gate | **Yes** (SMD buck stage) | **Yes** (`Q1`/`Q2` switch, `R9`) | Inspect & test all reflowed SMD parts **before** THT soldering blocks access. |
| **Stage 2** | Pre-Assembly Module & Breakout Verification | Finalize & test completed Board A | Check `U1` (`XIAO ESP32S3`) & `U2` (`TB6612FNG`) | Confirm modules work standalone before installing into carrier PCB. |
| **Stage 3** | Post-Through-Hole Assembly & Staged Power-On | *Covered in Stage 2* | **Yes** (no bike harness!) | Verify solder joints, rail impedances, `+5V_MOTOR`, `+5V_LOGIC` (`~4.6 V`), `+3V3`, and `J4` boot-off behavior. |
| **Stage 4** | End-of-Line (EOL) Functional & Safety Verification | *Integrated on Carrier* | **Yes** | Flash firmware and verify sensors, motor direction, `J4` screen switch, `J5` LED, `BZ1` buzzer, and BLE advertising. |

### Recommended Bench Equipment

- Digital multimeter (DMM) with continuity, resistance, diode-mode, and DC voltage ranges
- Current-limited DC bench power supply (`12.0 V` output, adjustable `100 mA`–`1 A` limit; `3.3 V` optional for standalone Stage 1 carrier gate test)
- USB-C data cable for `Seeed Studio XIAO ESP32S3` (`U1`)
- Magnifier, loupe, or inspection microscope (`5x`–`20x`) and ESD mat/wrist strap
- Optional: LCR meter / smart tweezers, oscilloscope (for `SW` node / `J4` soft-start ramp), thermal camera or IR thermometer, and BLE scanner app

---

## Stage 0 — Bare-Board Incoming Inspection & Continuity

Perform on every bare **Board A** (`ap63300_5v_breakout`) and **Board B** (`echelon_ex5s_controller`) PCB before applying solder paste or mounting components.

### 0.1 Visual Inspection

- Verify silkscreen markings, Pin 1 indicators, polarity markings (`D1`, `D2`, `D3`, `C5`, `C6`, `BZ1`), board revision, and `NPTH` mounting holes (`H1`–`H4` on carrier).
- Check copper pads and plated through-holes for lifted pads, incomplete plating, solder-mask defects, or bridged fine-pitch pads (`U3` TSOT-23-6 on Board A; `Q1` SO-8 and `Q2` SOT-23-3 on Board B).
- Verify `JP1` on the carrier PCB is cleanly **open** (unbridged copper pads).
- **Pass criteria:** Intact pads/mask, no exposed/bridged copper, flat boards.

### 0.2 Unpowered Rail-to-Rail Short Checks (Bare Boards)

Using a DMM in resistance (Ω) or continuity mode, confirm **open (`> 1 MΩ`, no beep)** between:

- **Board A (`ap63300_5v_breakout`):** `VIN` (`J1-1`) ↔ `GND`, `+12V_PROT` (`D1` cathode pad) ↔ `GND`, `+5V_BUCK_MAIN` (`TP2` / `J1-3`) ↔ `GND`, `VOUT_MCU` (`TP3` / `J1-4`) ↔ `GND`, `SW` (`L1` Pin 1) ↔ `GND`, and `VIN` ↔ `VOUT`.
- **Board B (`echelon_ex5s_controller`):** `+12V_RAW` (`J1-8` / `J3-1`) ↔ `GND`, `+12V_SCREEN` (`J4-1`) ↔ `GND`, `+5V_MOTOR` (`J3-3` / `C5+`) ↔ `GND`, `+5V_LOGIC` (`J3-4` / `C6+`) ↔ `GND`, `+3V3` (`J1-5`) ↔ `GND`, `+5V_MOTOR` ↔ `+5V_LOGIC` (`JP1` open), `+12V_RAW` ↔ `+5V_MOTOR`, and `POT_WIPER` (`J1-4`) ↔ `+3V3`/`GND`.

---

## Stage 1 — Post-Reflow / Pre-Through-Hole SMD Test Gate

Perform **immediately after SMD reflow and cooling**, **before** inserting or soldering any through-hole diodes, headers, electrolytic caps, piezo buzzer, or plug-in modules. Fixing a bridged TSOT-23-6, SO-8, or SOT-23-3 now avoids blocked probe access and protects downstream modules.

### 1.1 Visual / AOI Inspection (Both Boards, Unpowered)

Inspect under magnification (`5x`–`20x`) or Automated Optical Inspection (AOI):

- **Solder fillets:** Smooth concave wetting on all passives (`0805`, `1206`, `1210`) and IC leads (`U3` TSOT-23-6, `Q1` SO-8, `Q2` SOT-23-3); no cold, cracked, or starved joints.
- **Solder bridges:** Carefully check adjacent pins on `U3` (`AP63301QWU-7` fine-pitch TSOT-23-6), `Q1` (`SI4435DDY` SO-8 Pins 1–3/4/5–8), and `Q2` (`BSS138` SOT-23-3).
- **Orientation & Pin 1:** Verify `U3` Pin 1 (`FB`), `Q1` Pin 1 (`Source` dot), and `Q2` Pin 1 (`Gate`) match the silkscreen.
- **Passives:** Verify no tombstoning, billboards, shifted/skewed parts, or missing components.
- **Jumper check (Board B):** Confirm `JP1` remains **open** (no accidental paste/bridge).

### 1.2 Board A — Standalone 5V Buck Breakout (`ap63300_5v_breakout`)

SMD parts populated at this gate: `U3` (`AP63301QWU-7`), `L1` (`6.8 µH`), `C1` (`10 µF` 50V 1210), `C2A`/`C2B` (`22 µF` 16V 1206 ×2), `C3` (`100 nF` 0805), `C4` (`47 pF` 0805), `R1` (`158 kΩ`), `R2` (`30.1 kΩ`), `R3` (`100 kΩ`), `C10` (`22 µF` 16V 1206), `C11` (`100 nF` 0805). *(THT parts `D1`, `D2`, `J1` are **not** yet installed.)*

#### A. Unpowered Impedance & Passive Spot Checks

| Probe A | Probe B | Expected / Pass Criteria |
| --- | --- | --- |
| `+12V_PROT` (`D1` cathode pad / `C1+`) | `GND` | Charging RC curve, no dead short (`> 10 kΩ` settled) |
| `+5V_BUCK_MAIN` (`TP2` / `C2A+`) | `GND` | Charging RC curve, no dead short (`> 10 kΩ` settled) |
| `VOUT_MCU` (`TP3` / `C10+`) | `GND` | Charging RC curve, no dead short (`> 10 kΩ` settled) |
| `SW` (`U3` Pin 5 / `L1` Pin 1) | `GND` | Not shorted (`> 10 kΩ` settled; no beep) |
| `FB` (`U3` Pin 1) | `GND` | Measures `~30.1 kΩ` (`R2` resistance, verify `R2` is not wrong value or bridged) |
| `VOUT` (`TP2`) | `FB` (`U3` Pin 1) | Measures `~158 kΩ` (`R1` resistance; check value/soldering) |
| `+12V_PROT` (`D1` cathode pad) | `EN` (`TP1` / `U3` Pin 2) | Measures `~100 kΩ` (`R3` pull-up) |

#### B. Diode-Mode Check on `U3` (`AP63301QWU-7`)

With DMM in diode mode (**red** probe on `GND`, **black** probe on pin):

- Check `U3` Pin 3 (`VIN`), Pin 2 (`EN`), Pin 1 (`FB`), and Pin 5 (`SW`): expect consistent silicon ESD/body-diode drops (typically `~0.35 V–0.75 V`, never `~0.00 V` short and never `OL` open).

#### C. Current-Limited Powered Buck Bring-Up (Before Installing `D1`, `D2`, `J1`)

Because `D1` and `D2` are through-hole diodes, you can power and validate the entire SMD buck regulator **before** installing any THT parts:

1. Set DC bench supply to **`12.0 V` DC**, current limit **`150 mA`**.
2. Connect `+12 V` to the **`+12V_PROT` pad (`D1` cathode side — NOT `J1-1`)** and `GND` to `J1-2` (`GND`) pad.
3. Enable output and verify:
   - Current draw is very low (no current-limit trip; typically `< 15 mA` unloaded).
   - Output voltage at **`TP2` (`+5V_BUCK_MAIN`)**: **`4.90 V–5.15 V`** (nominal **`5.00 V`** from `0.8 × (1 + 158k / 30.1k)`).
   - Optional: Probe `EN` (`TP1`) — verify pulled up above `1.18 V` threshold (`~12 V` or internal clamp); pulling `TP1` to `GND` cleanly shuts off `+5V_BUCK_MAIN`.
   - Optional oscilloscope check: Confirm clean `~500 kHz` switching waveform on `SW` and low ripple on `TP2`.
   - Thermal check: No warm/hot spots on `U3`, `L1`, or `C1`.
4. Power off and rework any defect **before** soldering `D1`, `D2`, and `J1`.

### 1.3 Board B — Main Controller Carrier (`echelon_ex5s_controller`)

SMD parts populated at this gate: `Q1` (`SI4435DDY-T1-GE3` SO-8), `Q2` (`BSS138LT1G` SOT-23-3), `R4` (`100 kΩ`), `R5` (`22 kΩ`), `R6` (`1 kΩ`), `R7` (`100 kΩ`), `C12` (`100 nF` 0805), `R9` (`100 Ω` 0805). *(THT parts `U1`, `U2`, `J1`–`J5`, `C5`–`C9`, `D3`, `R8`, `BZ1` are **not** yet installed.)*

#### A. Unpowered Resistance & Continuity Checks

| Probe A | Probe B | Expected / Pass Criteria |
| --- | --- | --- |
| `Q1` Source (`+12V_RAW`, Pins 1–3) | `Q1` Gate (Pin 4) | `~100 kΩ` (`R4` pull-up; `C12` charges briefly) |
| `Q1` Gate (Pin 4) | `Q2` Drain | `~22 kΩ` (`R5`) |
| `Q2` Gate | `U1` `D7`/`GPIO 44` pad | `~1 kΩ` (`R6`) |
| `U1` `D7`/`GPIO 44` pad | `GND` | `~101 kΩ` (`R6` + `R7`) |
| `Q2` Gate | `GND` | `~100 kΩ` (`R7` boot-off pull-down) |
| `Q2` Source | `GND` | `< 1 Ω` (continuity beep) |
| `U1` `D6`/`GPIO 43` pad | `BZ1` Pin 1 (`+`) pad | `~100 Ω` (`R9`) |
| `+12V_RAW` (`J1-8` pad) | `+12V_SCREEN` (`J4-1` pad) | Open / high-Z (not shorted across `Q1`) |
| `+12V_SCREEN` (`J4-1` pad) | `GND` | Open / high-Z (no short) |

#### B. Diode-Mode Check on `Q1` & `Q2`

- **`Q1` (P-channel `SI4435DDY`) body diode:** Red probe on `Drain` (`+12V_SCREEN`, Pins 5–8), black probe on `Source` (`+12V_RAW`, Pins 1–3) → expect `~0.4 V–0.7 V`. Reverse probes → `OL`.
- **`Q2` (N-channel `BSS138`) body diode:** Red probe on `Source` (`GND`), black probe on `Drain` (`R5` node) → expect `~0.4 V–0.7 V`. Reverse probes → `OL`.

#### C. Optional Pre-THT High-Side Switch Functional Check

Can be run with jumper clips/probes on bare pads **before** soldering `U1`, `U2`, or connectors:

1. Apply **`12.0 V` DC** (current limit **`100 mA`**) to `+12V_RAW` (`J1-8` pad) and `GND` (`J1-9` pad).
2. With `U1` `D7`/`GPIO 44` pad **floating**: verify `+12V_SCREEN` (`J4-1` pad) is **`0 V` (OFF)** — confirms `R7`/`R4` boot-off fail-safe.
3. Briefly drive `D7`/`GPIO 44` pad to **`3.3 V`** (current-limited): verify `Q1` turns ON (`+12V_SCREEN` = **`~12.0 V`**; `Q1` gate ≈ `2.16 V`, i.e., $V_{GS} \approx -9.84\text{ V}$).
4. Optional oscilloscope check on `J4-1` while enabling `3.3 V`: confirm smooth **`~2–5 ms` soft-start rise** from `C12` (`100 nF`).
5. Disconnect `3.3 V` → verify `J4-1` returns to `0 V`.

---

## Stage 2 — Post-THT Breakout Finalization & Module Pre-Checks

### 2.1 Board A — Completed 4-Pin 5V Buck Breakout (`D1`, `D2`, `J1` Installed)

After soldering through-hole `D1` (`1N5822RLG`), `D2` (`1N5819-E3/54`), and `J1` (`1×4` header):

1. Visually inspect diode polarity bands:
   - **`D1` cathode band** faces `+12V_PROT` (`U3` Pin 3 / `C1+`), anode faces `J1-1` (`VIN`).
   - **`D2` cathode band** faces `J1-4` (`VOUT_MCU`), anode faces `+5V_BUCK_MAIN` (`J1-3` / `TP2`).
2. Confirm unpowered: no shorts between `J1` Pins 1–4 and `GND`.
3. Set bench supply to **`12.0 V` DC**, current limit **`250 mA`**, and connect to `J1-1` (`VIN`) and `J1-2` (`GND`):
   - `J1-3` (`VOUT` / `TP2`): **`4.90 V–5.15 V`** (nominal `5.0 V`).
   - `J1-4` (`VOUT_MCU` / `TP3`): **`4.45 V–4.85 V`** (nominal `~4.6 V` after `D2` Schottky drop).
   - Idle current: low (`< 20 mA` unloaded), no overheating.
4. *(Reverse-polarity check, optional)* Briefly apply `-12 V` (limit `100 mA`) to `J1-1` / `J1-2` → confirm `D1` blocks current (`0 mA`, `VOUT = 0 V`).

### 2.2 `U1` — `Seeed Studio XIAO ESP32S3` (Before Soldering/Socketing)

1. Inspect module pads/header pins visually (no bent pins or bridges).
2. Unpowered: confirm no dead short between `5V` and `GND`, or between `3V3` and `GND`.
3. Connect USB-C to a host PC (do **not** feed `5V` header pin simultaneously).
4. Verify USB/Serial enumeration and measure `3V3` pin to `GND`: **`3.20 V–3.40 V`**.
5. Disconnect USB.

### 2.3 `U2` — `Adafruit TB6612FNG` Motor Driver (Before Soldering/Socketing)

1. Inspect header pins and SMD parts visually.
2. Unpowered: confirm no dead short between `VM` and `GND`, `VCC` and `GND`, or `AO1`/`AO2` and `VM`/`VCC`/`GND`.

---

## Stage 3 — Post-Through-Hole Carrier Assembly & Staged Power-On

Perform after installing `C5`–`C9`, `D3`, `R8`, `BZ1`, `J1`–`J5`, `U1`, `U2`, and plugging Board A into `J3` (**with NO bike harness connected to `J1`, `J2`, `J4`, or `J5`**).

### 3.1 Solder, Jumper & Polarity Inspection (Unpowered)

- Inspect all THT joints for clean concave fillets and zero bridges on `J1`–`J5`, `U1`, `U2`, `C5`–`C9`, `D3`, `R8`, and `BZ1`.
- **Polarity checks:**
  - `C5` & `C6` (`470 µF` electrolytic): `+` matches `+5V_MOTOR` / `+5V_LOGIC`; `-` stripe matches `GND`.
  - `D3` (`1N5819` catch diode): cathode band faces `+12V_SCREEN` (`J4-1`), anode faces `GND`.
  - `BZ1` (`PS1240P02BT` piezo): `+` pin faces `R9` (`D6`/`GPIO 43` side), `-` pin faces `GND`.
- **Jumper check (`JP1`):**
  - Using 4-pin `ap63300_5v_breakout` in `J3` (Pins 1–4): **`JP1` MUST be OPEN**.
  - Using fallback 3-pin regulator in `J3` (Pins 1–3 only): **`JP1` MUST be bridged**.
- **Orientation check:** Board A `J1-1` (`VIN`) aligns with carrier `J3-1` (`+12V_RAW`).

### 3.2 Unpowered Rail-to-Rail Short Checks (Assembled Carrier)

With **no USB cable** and **no bike harnesses** attached:

| Probe A | Probe B | Pass Criteria |
| --- | --- | --- |
| `+12V_RAW` (`J1-8` / `J3-1`) | `GND` (`J1-9`) | Not shorted (`> 10 kΩ` settled) |
| `+12V_SCREEN` (`J4-1`) | `GND` (`J4-2`) | Not shorted |
| `+5V_MOTOR` (`J3-3` / `C5+`) | `GND` (`C5-`) | Not shorted (rises as `C5` charges) |
| `+5V_LOGIC` (`J3-4` / `C6+`) | `GND` (`C6-`) | Not shorted (rises as `C6` charges) |
| `+3V3` (`J1-5`) | `GND` (`J1-3`) | Not shorted |
| `POT_WIPER` (`J1-4`) | `+3V3` (`J1-5`) / `GND` (`J1-3`) | Not shorted (`C9` charges briefly) |
| `MOTOR_A_POS` (`J1-1`) | `MOTOR_A_NEG` (`J1-2`) | Not shorted |

### 3.3 Current-Limited Power-On (No Bike Harness Connected)

1. Confirm `J1`, `J2`, `J4`, `J5` are **unplugged** and `U1` USB-C is **unplugged**.
2. Set bench supply to **`12.0 V` DC**, current limit **`250 mA`**.
3. Double-check polarity and connect `+12 V` to **`J1` Pin 8 (`+12V_RAW`)** and `GND` to **`J1` Pin 9 (`GND`)**.
4. Enable power: verify steady idle current (no `250 mA` limit trip; no smoke, odor, or hot parts).
5. Measure DC voltages with respect to `GND` (`J1` Pin 9):

| Rail / Signal | Probe Point | Expected Range | Notes |
| --- | --- | --- | --- |
| `+12V_RAW` | `J1-8` / `J3-1` | `11.5 V–12.5 V` | Matches bench supply |
| `+5V_MOTOR` | `J3-3` / `C5+` / `U2` `VM` | `4.90 V–5.15 V` | Unisolated buck output |
| `+5V_LOGIC` (4-pin breakout) | `J3-4` / `C6+` / `U1` `5V` | `4.45 V–4.85 V` | `~4.6 V` via `D2` (`4.9–5.15 V` if 3-pin fallback + `JP1` bridged) |
| `+3V3` (at `U1` / `U2`) | `U1` `3V3` / `U2` `VCC` | `3.20 V–3.40 V` | XIAO onboard regulator |
| **`+3V3` (`POT_3V3`, critical)** | **`J1-5`** | **`3.20 V–3.40 V`** | **MUST be `+3V3`, NEVER `+5V`!** |
| `+12V_SCREEN` (unflashed/reset) | `J4-1` | **`0 V`** | `R7`/`R4` keep screen OFF while `D7`/`GPIO 44` is high-Z |

> [!WARNING]
> **Critical Safety Gate:** If `J1` Pin 5 reads above `3.4 V` (e.g., `~5 V`), **STOP IMMEDIATELY**. Do not connect the bike potentiometer until resolved.

---

## Stage 4 — End-of-Line (EOL) Functional & Safety Verification

Perform after Stage 3 passes completely.

### 4.1 Firmware Flashing

1. Connect `U1` (`Seeed Studio XIAO ESP32S3`) over USB-C.
2. Flash the firmware (applies `default_8MB.csv` dual-slot OTA layout):
   ```bash
   pio run -e seeed_xiao_esp32s3 -t upload
   ```
   *(Or for drop-in XIAO ESP32C6 / breadboard builds, use `-e seeed_xiao_esp32c6` / `-e esp32-c6-devkitc-1`; see [`docs/wifi-ota.md`](wifi-ota.md) and `scripts/upload_firmware.py`.)*
3. Open a serial monitor (`pio device monitor`) and confirm clean boot with no brownout resets or crash loops.

### 4.2 Functional Smoke Tests

Use a bench test harness or the bike harness once mechanical end-stops are clear. XIAO ESP32S3 pins below match [`docs/pinouts.md`](pinouts.md) and [`include/pins.h`](../include/pins.h).

| Subsystem | Pins / Nets (`XIAO ESP32S3`) | Test Action | Pass Criteria |
| --- | --- | --- | --- |
| **Potentiometer ADC** | `J1-4` (`POT_WIPER`) → `D2`/`GPIO 3`, `J1-5` (`+3V3`) | Rotate pot (or sweep `0–3.3 V`) | Serial ADC tracks smoothly; safe bike range `400–1920` raw ADC. Never exceeds `3.3 V`. |
| **Cadence Sensor** | `J1-6` (`CADENCE`) → `D0`/`GPIO 1`, `J1-7` (`GND`) | Pulse to `GND` (respect `240 ms` debounce) | Pulses register cleanly; RPM drops to `0` after `3000 ms` timeout. |
| **Rotary Encoder** | `J2-1` (`ENC_A`) → `D4`/`GPIO 5`, `J2-2` (`ENC_B`) → `D5`/`GPIO 6`, `J2-3` (`GND`) | Rotate CW and CCW | Increments/decrements cleanly in both directions without erratic jumps. |
| **Motor — Stopped** | `STBY` (`D10`/`GPIO 9`), `AIN1` (`D9`/`GPIO 8`), `AIN2` (`D8`/`GPIO 7`), `PWMA` (`D3`/`GPIO 4`) | Send serial `'s'` | `STBY=LOW` (`0 V`), `AIN1=LOW`, `AIN2=LOW`, `PWMA=0%`; motor stopped. |
| **Motor — Forward** | Same as above → `J1-1`/`J1-2` (`MOTOR_A_POS`/`NEG`) | Send serial `'f'` (brief pulse first!) | `STBY=HIGH` (`~3.3 V`), `AIN1=HIGH`, `AIN2=LOW`, `PWMA=80%`; **Pot ADC increases**. |
| **Motor — Reverse** | Same as above | Send serial `'r'` (brief pulse first!) | `STBY=HIGH` (`~3.3 V`), `AIN1=LOW`, `AIN2=HIGH`, `PWMA=80%`; **Pot ADC decreases**. |
| **Switched `12 V` Screen (`J4`)** | `D7`/`GPIO 44` → `Q2`/`Q1` → `J4-1` (`+12V_SCREEN`), `J4-2` (`GND`) | Boot device (then test standby timeout / activity wake) | `~12.0 V` at `J4-1` when awake (smooth `~2–5 ms` soft-start); `0 V` when in standby or reset. |
| **Frame Status LED (`J5`)** | `D1`/`GPIO 2` → `R8` (`100 Ω`) → `J5-2` (`+`), `J5-1` (`GND`) | Observe LED on boot/BLE states | Illuminates and follows patterns in [`docs/frame-led.md`](frame-led.md). |
| **Wake Piezo Buzzer (`BZ1`)** | `D6`/`GPIO 43` → `R9` (`100 Ω`) → `BZ1+`, `BZ1-` (`GND`) | Power-cycle / wake trigger | Audible boot/wake chime from `BZ1` (faint click on cold power-on is normal). |
| **BLE Advertising** | 2.4 GHz BLE (NimBLE) | Scan from phone/laptop | Advertises `0bf669f0-45f2-11e7-9598-0800200c9a66` as `ECHEX-5s-109843` (`0x69f1`). |
| **Wi-Fi OTA (Optional)** | BLE Maintenance/OTA service | Follow [`docs/wifi-ota.md`](wifi-ota.md) | Only if OTA credentials are configured; confirm motor lockdown during update. |

### 4.3 Mechanical & Electrical Safety Checklist

- [ ] Motor polarity confirmed: `'f'` increases potentiometer ADC and `'r'` decreases it.
- [ ] `J1-5` (`+3V3`) verified at `3.20 V–3.40 V`, never `5 V`.
- [ ] `12 V` input polarity at `J1-8`/`J1-9` and output polarity at `J4-1`/`J4-2` verified before plugging in bike display.
- [ ] `JP1` matches installed regulator (`OPEN` for 4-pin breakout, `BRIDGED` only for 3-pin regulator).
- [ ] All connectors (`J1`–`J5`) seated securely with strain relief and no stray strands.
- [ ] Serial `'s'` leaves motor stopped and `STBY` `LOW` (`0 V`).

---

## Printable Manufacturing Test Record Template

```text
================================================================
  Exercise-Bike Hardware — Manufacturing Test Record
================================================================
Unit / Serial ID : ________________________
Board A Rev (5V) : ________________________   (4-pin AP63301 / 3-pin fallback)
Board B Rev      : ________________________   (MCU: XIAO ESP32S3 / ESP32C6)
Firmware Version : ________________________
Operator         : ________________________   Date: ____-__-__

[ Stage 0 — Bare-Board Incoming ]
  Board A visual & open rail/SW checks                : [ ] PASS  [ ] FAIL  [ ] N/A
  Board B visual, JP1 open, & rail checks             : [ ] PASS  [ ] FAIL

[ Stage 1 — Post-Reflow / Pre-THT SMD Gate ]
  Board A visual/AOI (U3 TSOT-23-6, L1, C/R)          : [ ] PASS  [ ] FAIL  [ ] N/A
  Board A unpowered checks (R1=158k, R2=30.1k, R3=100k): [ ] PASS  [ ] FAIL  [ ] N/A
  Board A powered @ +12V_PROT (TP2: ______ V)         : [ ] PASS  [ ] FAIL  [ ] N/A
  Board B visual/AOI (Q1 SO-8, Q2 SOT-23-3, R4-R7/R9) : [ ] PASS  [ ] FAIL
  Board B unpowered R/diode checks (Q1, Q2, R4-R7/R9) : [ ] PASS  [ ] FAIL
  Board B switch check (J4=0V float, 12V @ 3.3V gate) : [ ] PASS  [ ] FAIL  [ ] SKIP

[ Stage 2 — Breakout Finalization & Module Pre-Checks ]
  Board A w/ D1,D2,J1 (VOUT: ____ V, VOUT_MCU: ____ V): [ ] PASS  [ ] FAIL  [ ] N/A
  U1 XIAO ESP32S3 (USB OK, 3V3: _____ V)              : [ ] PASS  [ ] FAIL
  U2 TB6612FNG (visual & unpowered short checks)      : [ ] PASS  [ ] FAIL

[ Stage 3 — Post-THT Carrier Assembly & Power-On (No Bike) ]
  Solder inspection, C5/C6/D3/BZ1 polarity, JP1 state : [ ] PASS  [ ] FAIL
  Unpowered rail/POT/MOT short checks                 : [ ] PASS  [ ] FAIL
  Idle current @ 12.0 V (limit 250 mA): _______ mA    : [ ] PASS  [ ] FAIL
  +12V_RAW @ J1-8 / J3-1              : _______ V     : [ ] PASS  [ ] FAIL
  +5V_MOTOR @ J3-3 / C5+ / U2 VM      : _______ V     : [ ] PASS  [ ] FAIL
  +5V_LOGIC @ J3-4 / C6+ / U1 5V      : _______ V     : [ ] PASS  [ ] FAIL
  +3V3 @ J1-5 (MUST be 3.3 V!)        : _______ V     : [ ] PASS  [ ] FAIL
  +12V_SCREEN @ J4-1 (unflashed/reset): _______ V (0V): [ ] PASS  [ ] FAIL

[ Stage 4 — End-of-Line Functional & Safety ]
  USB flash & clean serial boot                       : [ ] PASS  [ ] FAIL
  POT_WIPER (D2/GPIO 3) ADC sweep                     : [ ] PASS  [ ] FAIL
  CADENCE (D0/GPIO 1) pulse & timeout                 : [ ] PASS  [ ] FAIL
  ENC_A/ENC_B (D4/GPIO 5, D5/GPIO 6) CW/CCW steps     : [ ] PASS  [ ] FAIL
  Motor 's' (STBY=LOW), 'f' (+ADC), 'r' (-ADC)        : [ ] PASS  [ ] FAIL
  J4 +12V_SCREEN (12V awake, 0V standby)              : [ ] PASS  [ ] FAIL
  J5 Frame LED patterns & BZ1 wake chime              : [ ] PASS  [ ] FAIL
  BLE advertising (ECHEX-5s-109843)                   : [ ] PASS  [ ] FAIL
  Safety checklist complete                           : [ ] PASS  [ ] FAIL

Overall Result : [ ] PASS   [ ] FAIL (Hold / Rework)
Notes / Defects:
________________________________________________________________
________________________________________________________________
```
