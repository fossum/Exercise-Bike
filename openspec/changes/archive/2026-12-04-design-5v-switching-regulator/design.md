# Design

## Context

See [proposal.md](proposal.md) for motivation and scope.

Current repository state:
- Firmware targets `esp32-c6-devkitc-1` (`platformio.ini`, `include/pins.h`) with `GPIO 2` (`POT_PIN`), `GPIO 4` (`CADENCE_PIN`), `GPIO 5`/`6` (`ENC_PIN_B`/`A`), `GPIO 7` (`PIN_STBY`), `GPIO 19`/`20` (`PIN_AIN2`/`1`), and `GPIO 21` (`PIN_PWM`).
- `docs/pinouts.md` documents the 9-pin bike connector where Pin 8 is `+12V DC` and Pin 9 is `12V GND`, and the potentiometer is powered from the `3.3V` rail.
- No KiCad schematic or PCB files exist in the repository yet; `echelon_ex5s_controller.kicad_sch` / `.kicad_pcb` and `hardware/ap63300_breakout/` are planned hardware artifacts.
- Physical PCB fabrication and bench verification are deferred until the initial PCB is created.

## Goals / Non-Goals

**Goals:**
- Achieve `90%+` step-down conversion efficiency from `+12V` to `+5V` with `3A` continuous output headroom.
- Isolate the `ESP32-C6-DevKitC-1` logic rail (`+5V_LOGIC`) and `POT_WIPER` ADC from `TB6612FNG` brushed DC motor current transients and voltage dips.
- Make the `AP63300QWU-7` buck sub-circuit reusable up to `32V` input as both a standalone `0.1"`-pitch breadboard breakout and an integrated main-PCB power stage.
- Specify concrete DigiKey-sourced MPNs, pin-level connections, and PCB layout rules so KiCad schematic/PCB creation is unambiguous.

**Non-Goals:**
- Creating or editing firmware source files (firmware already controls `PIN_STBY` on `GPIO 7` and reads `POT_PIN` on `GPIO 2`).
- Physical board bring-up, oscilloscope ripple testing, or thermal characterization in this change (deferred until the initial PCB exists).
- USB-5V vs. buck-5V ideal-diode OR-ing (the `ESP32-C6-DevKitC-1` already has onboard USB/5V power-path diodes; `D2` additionally blocks reverse flow from `ESP32` 5V back into `+5V_MOTOR`).

## Decisions

### 1. Synchronous Buck IC: Diodes Inc. `AP63300QWU-7` (TSOT-23-6)
- **Choice**: `AP63300QWU-7` (3.8V–32V input, 3A continuous, 500 kHz switching frequency, integrated synchronous MOSFETs, PFM/PWM light-load efficiency, 0.8V feedback reference, precision 1.18V `EN` threshold).
- **Rationale**: Integrated synchronous rectification achieves >90% efficiency at 12V→5V without an external catch diode, fits in a compact TSOT-23-6 footprint, and provides 3A continuous headroom (4.5A peak current limit) to handle simultaneous ESP32-C6 Wi-Fi OTA TX bursts and resistance motor actuation.
- **Alternatives considered**:
  - Linear regulator (7805/AMS1117): Unacceptable thermal dissipation (`(12V - 5V) × 1A = 7W`).
  - Drop-in 3-pin switching module (e.g., Recom R-78E5.0): Lower current rating (0.5A–1A) and higher unit cost; less flexible for PCB integration.
  - 2A buck IC (e.g., `AP63205` / `TPS54202`): Tighter margin when sharing the 5V rail with the motor driver (`TB6612FNG`).

### 2. Pin-Level Connections & Passive Selection (`AP63300QWU-7`)
- **Pin 1 (`FB`)**: Resistor divider `R1 = 158kΩ` (1%, 0805) from `+5V_BUCK_MAIN` to `FB`, `R2 = 30.1kΩ` (1%, 0805) from `FB` to `GND`, plus `C4 = 47pF` (50V C0G/NP0, 0805) feedforward cap across `R1` for transient stability. Target voltage: $V_{\text{OUT}} = 0.8\text{ V} \times (1 + 158\text{ k}\Omega / 30.1\text{ k}\Omega) = 4.999\text{ V}$.
- **Pin 2 (`EN`)**: Rated up to 35V; tie to `+12V_PROT` via `100kΩ` pull-up or leave floating for automatic startup. Exposed on the standalone breakout 1×4 header for external enable/UVLO control.
- **Pin 3 (`VIN`)**: Connected to `+12V_PROT` and bypassed by `C1 = 10µF` 50V X7R (`1210B106M500CT`, 1210) — 50V rating avoids severe DC-bias capacitance derating and supports full 32V input reuse.
- **Pin 4 (`GND`)**: Connected directly to the solid ground plane with immediate stitching vias.
- **Pin 5 (`SW`)**: Connected to `L1` Pin 1 (`6.8µH`, `SRR1260-6R8Y`, 6.3A `I_sat`, 18mΩ DCR; or `SPM6545VT-6R8M-D` for compact layout) and `C3` Pin 1.
- **Pin 6 (`BST`)**: Connected to `C3 = 100nF` 50V X7R (0805) to `SW` for high-side N-MOSFET gate drive.
- **Output Bulk**: `C2A || C2B` (`2 × GRM319R61C226ME15D`, 22µF 16V X5R 1206 = 44µF nominal) to keep output ripple low and ESR minimal.

### 3. Power Distribution & Split-Rail Isolation Tree
```text
+12V_RAW ──[ D1: 1N5822RLG ]──> +12V_PROT ──> [ C1: 10uF 50V ] ──> U3 (AP63300QWU-7)
                                                                          │
                                                                   [ L1: 6.8uH ]
                                                                          │
                                                                 [ C2A || C2B: 44uF ]
                                                                          │
                                                                    +5V_BUCK_MAIN
                                                                          │
                         ┌────────────────────────────────────────────────┴────────────────────────────────────────────────┐
                         ▼ (+5V_MOTOR — Unfiltered by Diode)                                                               ▼ (+5V_LOGIC — Diode Isolated)
            [ C5: 470uF ] || [ C7: 100nF ]                                                                           [ D2: 1N5819-E3/54 ]
                         │                                                                                                 │
                         ▼                                                                                                 ▼
                 U2: TB6612FNG (VM)                                                                                   +5V_ESP32 (~4.6V)
                                                                                                                           │
                                                                                                              [ C6: 470uF ] || [ C8: 100nF ]
                                                                                                                           │
                                                                                                                           ▼
                                                                                                              U1: ESP32-C6 (5V Pin)
```

- **Reverse-polarity protection (`D1: 1N5822RLG`)**: 40V/3A Schottky diode in series with the `+12V` input rail. Note on connector pin mapping: `docs/pinouts.md` assigns `+12V DC` to **Pin 8** (and `12V GND` to **Pin 9**) on the 9-pin bike connector; if the main controller schematic routes bike power through the 9-pin connector directly, `D1` goes in series with Pin 8 (`+12V DC`), whereas if a separate 2-pin power header `J1` is used, `D1` goes in series with `J1` Pin 1.
- **Logic isolation (`D2: 1N5819-E3/54`)**: 40V/1A Schottky diode between `+5V_BUCK_MAIN` and `+5V_LOGIC` (`+5V_ESP32`). Motor startup/stall dips on `+5V_MOTOR` cannot drain `C6` (`470µF` `EEU-FK1E471`) or `C8` (`100nF` `K104K15X7RF53L2`), holding up the ESP32-C6 through transient motor loads. The ~0.4V forward drop leaves ~4.6V at the `ESP32-C6-DevKitC-1` `5V` pin, well above the onboard 3.3V LDO's dropout voltage (~3.6V–4.3V depending on load).
- **Motor branch (`+5V_MOTOR`)**: Powered directly from `+5V_BUCK_MAIN` (no series isolation diode drop) with local bulk (`C5: 470µF/25V`) and high-frequency (`C7: 100nF/50V`) decoupling adjacent to `U2` (`TB6612FNG`) `VM`.
- **ADC filtering (`C9: 100nF`)**: Retained on `POT_WIPER` (`GPIO 2`) to `GND` to attenuate residual switching/brush noise before the 12-bit ADC.
- **Standby control**: `GPIO 7` (`PIN_STBY`) wired directly to `U2` `STBY` so the firmware's existing standby sequencing disables the H-bridge when idle.

### 4. Dual Form Factor: Standalone Breakout + Main PCB Integration
- **Standalone Breakout (`hardware/ap63300_breakout/`)**: KiCad 7/8 sub-project (`ap63300_5v_breakout.kicad_pro`, `.kicad_sch`, `.kicad_pcb`) containing `U3`, `L1`, `C1`, `C2A`, `C2B`, `C3`, `C4`, `R1`, `R2` routed to a single `1×4` `2.54mm` (`0.1"`) header (`VIN`, `GND`, `EN`, `VOUT`). Enables bench validation on a breadboard before fabricating the full controller PCB and cross-project reuse up to 32V.
- **Main Controller (`echelon_ex5s_controller`)**: Integrates the discrete `AP63300QWU-7` sub-circuit directly on the main PCB, with an optional 4-pin socket footprint if mounting the breakout module during early revisions.

### 5. PCB Layout Rules
1. **Hot-loop minimization**: `C1` (10µF 50V) placed `< 2mm` from `U3` Pin 3 (`VIN`) and Pin 4 (`GND`).
2. **Ground plane**: Uninterrupted `B.Cu` solid ground pour with multiple stitching vias next to `U3` Pin 4 and `C1`/`C2A`/`C2B` ground pads.
3. **Current/thermal copper**: Wide copper polygons (≥1.5mm width on 1 oz copper for 3A capacity) for `VIN`, `SW`, `+5V_BUCK_MAIN`, and `+5V_MOTOR`, while keeping the `SW` node area compact to limit radiated EMI.
4. **Analog/sensor keep-out**: Route `POT_WIPER` (`GPIO 2`), `ENC_A`/`B` (`GPIO 6`/`5`), and `CADENCE` (`GPIO 4`) away from `L1` and `SW`.

### 6. Bill of Materials (DigiKey Sourcing)

**A. 5V Synchronous Buck Regulator Stage (`U3`)**

| RefDes | Component | MPN | Package | Specs / Role | Qty |
| :--- | :--- | :--- | :--- | :--- | :---: |
| `U3` | Synchronous Buck IC | `AP63300QWU-7` | TSOT-23-6 | 3.8V–32V In, 5.0V Out, 3A Max, 500kHz, PFM/PWM | 1 |
| `L1` | Shielded Power Inductor | `SRR1260-6R8Y` (or `SPM6545VT-6R8M-D`) | SMD | 6.8µH, 6.3A Isat, 18mΩ DCR | 1 |
| `C1` | Input Bulk Capacitor | `1210B106M500CT` | 1210 | 10µF, 50V, X7R | 1 |
| `C2A, C2B` | Output Bulk Capacitors | `GRM319R61C226ME15D` | 1206 | 22µF, 16V, X5R (44µF nominal parallel) | 2 |
| `C3` | Bootstrap Capacitor | Generic MLCC (Yageo/KEMET) | 0805 | 100nF, 50V, X7R (`BST` to `SW`) | 1 |
| `C4` | Feedforward Capacitor | Generic MLCC (e.g., `C0805C470J5GACTU`) | 0805 | 47pF, 50V, C0G/NP0 (parallel with `R1`) | 1 |
| `R1` | Feedback Top Resistor | Generic Thick/Thin Film | 0805 | 158kΩ, 1% (`+5V_BUCK_MAIN` to `FB`) | 1 |
| `R2` | Feedback Bottom Resistor | Generic Thick/Thin Film | 0805 | 30.1kΩ, 1% (`FB` to `GND`) | 1 |

**B. Rail Isolation & Transient Suppression**

| RefDes | Component | MPN | Package | Specs / Role | Qty |
| :--- | :--- | :--- | :--- | :--- | :---: |
| `D1` | Reverse-Polarity Input Diode | `1N5822RLG` (onsemi) | DO-201AD (TH) | 40V, 3A Schottky on `+12V` input | 1 |
| `D2` | Logic Rail Isolation Diode | `1N5819-E3/54` (Vishay) | DO-41 (TH) | 40V, 1A Schottky isolating ESP32 `5V` | 1 |
| `C5, C6` | Local Rail Bulk Capacitors | `EEU-FK1E471` (Panasonic) | Radial TH (8×15mm) | 470µF, 25V Low-ESR (`TB6612 VM`, `ESP32 5V`) | 2 |
| `C7, C8, C9` | High-Freq Decoupling Caps | `K104K15X7RF53L2` (`BC3324-ND`) | Radial TH (2.5mm LS) | 100nF, 50V, X7R (`VM`, `ESP32 5V`, `POT_WIPER`) | 3 |

## Risks / Trade-offs

- **Motor operating voltage at 5V (`+5V_MOTOR`)** → `TB6612FNG` `VM` is supplied from `+5V_BUCK_MAIN` rather than `+12V`, which reduces motor speed/torque compared to 12V drive while keeping total motor + logic power within the single 3A buck budget. If higher resistance actuator torque is later needed, `VM` can be moved upstream to `+12V_PROT` without altering the logic branch.
- **`1N5819` (`D2`) forward drop (~0.4V) and 1A rating** → At ~500mA peak ESP32-C6 Wi-Fi OTA TX bursts, `D2` stays well within its 1A rating and ~4.6V remains above the DevKitC-1 onboard 3.3V LDO dropout; however, adding high-current 5V peripherals downstream of `D2` would require a higher-current Schottky diode.
- **No input fuse or TVS diode in the initial BOM** → `D1` protects against reverse polarity and `C1` is 50V-rated, but catastrophic short-circuit or high-energy load-dump protection relies on the bike's external 12V power brick current limit. A resettable PTC fuse and 15V–18V TVS diode can be added in a future PCB revision if bench testing reveals supply spikes.
- **Connector pin numbering alignment** → `docs/pinouts.md` places `+12V DC` on Pin 8 of the 9-pin bike connector while the draft hardware notes reference `J1 Pin 1`. Schematic capture must verify the actual connector designator and pin number before PCB layout.
