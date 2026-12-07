# Design

## Context

Commit `a95eab6` introduced two KiCad 7/8 projects under `hardware/` along with the baseline `power-regulation` specification (`openspec/specs/power-regulation/spec.md`), `docs/hardware_design.md`, and `hardware/BOM.csv`:

- `hardware/ap63300_breakout/` (`ap63300_5v_breakout.*`): currently implements only the core `AP63300QWU-7` buck stage (`U3`, `L1`, `C1`, `C2A`, `C2B`, `C3`, `C4`, `R1`, `R2`) on a `1×4` header ordered `Pin 1 = VIN`, `Pin 2 = GND`, `Pin 3 = EN`, `Pin 4 = VOUT` (no `D1`, no `D2`, no `R3`).
- `hardware/echelon_ex5s_controller/` (`echelon_ex5s_controller.*`): currently embeds the entire discrete `AP63300QWU-7` stage plus `D1`, `D2`, `R3`, and `C5`–`C9` directly on the main controller PCB.

To make the breakout board a drop-in replacement for standard 3-pin 12V-to-5V regulators (`VIN`, `GND`, `VOUT`) while adding an optional 4th pin for isolated microcontroller power—and to eliminate duplicate regulator circuitry on the main controller—both KiCad projects will be refactored around a shared `1×4` `2.54mm` regulator module interface.

## Goals / Non-Goals

**Goals:**
- Make `hardware/ap63300_breakout/` a completely self-contained, standalone KiCad project exposing a `1×4` `2.54mm` (`0.1"`) header ordered:
  1. `Pin 1`: `VIN` (`+12V_RAW`, 3.8V–32V DC input)
  2. `Pin 2`: `GND`
  3. `Pin 3`: `VOUT` (`+5V_BUCK_MAIN`, unisolated primary 5V output, up to 3A)
  4. `Pin 4`: `VOUT_MCU` (`+5V_LOGIC`, `~4.6V` diode-isolated, locally decoupled microcontroller 5V output)
- Include input reverse-polarity protection (`D1`: `1N5822RLG`), logic isolation (`D2`: `1N5819-E3/54`) with local decoupling, and auto-start enable (`R3`: `100kΩ` + off-header `TP_EN`) directly on the standalone breakout.
- Refactor `hardware/echelon_ex5s_controller/` to accept the 4-pin breakout via a `1×4` `2.54mm` socket (`J3`) plus an open-by-default Pin 3↔Pin 4 solder bridge (`JP1`), enabling plug-and-play fallback to any standard 3-pin 12V-to-5V regulator on Pins 1–3.
- Keep `hardware/BOM.csv`, `docs/hardware_design.md`, and `README.md` 100% aligned with both schematics and PCBs.

**Non-Goals:**
- Changing firmware code or GPIO pin assignments (`include/pins.h` remains untouched).
- Adding a separate 3.3V LDO on Pin 4 (the `ESP32-C6-DevKitC-1` onboard 3.3V LDO regulates from the `~4.6V` `+5V_LOGIC` rail on its `5V` pin, which is also what allows Pin 3 (`5V`) to be bridged safely to Pin 4 when using a 3-pin regulator).
- Physical fabrication or bench bring-up in this change.

## Architecture & Pinout

```text
Standalone Breakout (hardware/ap63300_breakout/)
┌────────────────────────────────────────────────────────────────────────────┐
│ J1-1 (VIN) ──[ D1: 1N5822RLG ]──> +12V_PROT ──┬──[ R3: 100k ]──> EN (TP_EN)│
│                                               ├──[ C1: 10uF/50V ]──> GND   │
│                                               └──> U3 (AP63300QWU-7)       │
│                                                      │ SW + C3 (100nF/50V) │
│                                                 [ L1: 6.8uH ]              │
│                                                      │ + C2A||C2B (2x22uF) │
│                                                      │ + R1/R2/C4 FB       │
│                                                +5V_BUCK_MAIN               │
│                                                      ├──> J1-3 (VOUT, 5V)  │
│                                                      └──[ D2: 1N5819 ]──┐  │
│                                                                         ├──> J1-4 (VOUT_MCU, ~4.6V)
│ J1-2 (GND) ───────────────────────────────────────> Solid B.Cu GND     [C10: 22uF || C11: 100nF]
└────────────────────────────────────────────────────────────────────────────┘

Main Controller Carrier (hardware/echelon_ex5s_controller/)
  J1 Pin 8 (+12V_RAW) ──> J3-1 (VIN)
  Common GND          ──> J3-2 (GND)
  J3-3 (VOUT)         ──> +5V_MOTOR ──┬── [ C5: 470uF || C7: 100nF ] ──> U2 (TB6612FNG VM)
                                      │
                                  [ JP1: Open-by-default Solder Bridge ]
                                      │
  J3-4 (VOUT_MCU)     ──> +5V_LOGIC ──┴── [ C6: 470uF || C8: 100nF ] ──> U1 (ESP32-C6 5V Pin)
```

### `1×4` Regulator Header Interface (`2.54mm` Pitch)

| Pin | Breakout Label | Carrier Net | Standard 3-Pin Regulator Match | Electrical Role |
| :---: | :--- | :--- | :---: | :--- |
| `1` | `VIN` | `+12V_RAW` | Pin 1 (`VIN`) | Raw DC input (`3.8V–32V` on breakout; `+12V` on bike). Protected by `D1` on breakout. |
| `2` | `GND` | `GND` | Pin 2 (`GND`) | Common power and logic ground return. |
| `3` | `VOUT` | `+5V_MOTOR` | Pin 3 (`VOUT`) | Unisolated regulated `+5.0V` output (up to `3A` continuous). Drives `TB6612FNG` `VM` on carrier. |
| `4` | `VOUT_MCU` | `+5V_LOGIC` | *(Unpopulated — bridge `JP1`)* | Diode-isolated (`D2`), locally decoupled `~4.6V` output for microcontroller `5V` input (`ESP32-C6`). |

## Decisions

### 1. Reuse existing BOM SMD capacitors for breakout Pin 4 local decoupling (`C10`, `C11`)
- **Decision**: Place compact SMD ceramic decoupling on the breakout's `VOUT_MCU` net immediately after `D2`: `C10 = 22µF` 16V X5R 1206 (`GRM319R61C226ME15D`, same MPN as `C2A`/`C2B`) in parallel with `C11 = 100nF` 50V X7R 0805 (same MPN as `C3`). Keep the large radial through-hole bulk reservoirs (`C5`, `C6`: `470µF` 25V low-ESR `EEU-FK1E471` and `C7`, `C8`: `100nF` 50V) on the main controller carrier PCB adjacent to `U2` and `U1`.
- **Rationale**: Keeps the standalone breakout compact and breadboard-friendly without adding new unique BOM part numbers, provides immediate local filtering on Pin 4 for standalone breadboard prototyping, and preserves high-capacitance hold-up (`470µF`) right at the `ESP32-C6` and `TB6612FNG` pins on the carrier PCB where transient currents flow.
- **Alternatives considered**: Placing `470µF` (`8×15mm` radial) directly on the breakout — rejected because an `8×15mm` electrolytic dominates the compact breakout footprint and still benefits from carrier-side proximity to `U1`.

### 2. Move `D1` (`1N5822RLG`) onto the breakout input and expose `EN` via `TP_EN`
- **Decision**: Place `D1` (`1N5822RLG`, 40V/3A Schottky) between `J1` Pin 1 (`VIN`) and `+12V_PROT` on the breakout, tie `U3` Pin 2 (`EN`) to `+12V_PROT` via `R3` (`100kΩ`, 0805) for guaranteed auto-start, and add an off-header test pad `TP_EN` (`TestPoint:TestPoint_Pad_D1.5mm`) on the `EN` net.
- **Rationale**: Guarantees reverse-polarity protection both on the breadboard and on the carrier PCB when the breakout is used, frees header Pin 3 to carry `VOUT` (matching standard 3-pin regulators), and retains external enable/shutdown access via `TP_EN` when needed.
- **Alternatives considered**: Keeping `D1` on the main controller — rejected per user decision so the standalone breakout is self-protected across all projects.

### 3. Carrier PCB `1×4` socket (`J3`) + open-by-default solder jumper (`JP1`)
- **Decision**: Replace the embedded `AP63300QWU-7` buck stage on `hardware/echelon_ex5s_controller/` with a `1×4` `2.54mm` vertical pin-header socket (`J3`) and a `Jumper:SolderJumper-2_P1.3mm_Open_Pad1.0x1.5mm` (`JP1`) bridging Pin 3 (`+5V_MOTOR`) to Pin 4 (`+5V_LOGIC`). Add clear silkscreen annotations marking Pins 1–3 for a 3-pin regulator and `"BRIDGE JP1 IF 3-PIN REG"`.
- **Rationale**: Gives the carrier board zero-overhead compatibility with both the custom 4-pin isolated AP63300 breakout (`JP1` open) and off-the-shelf 3-pin 12V-to-5V modules (`JP1` bridged with solder), while significantly simplifying carrier PCB assembly (eliminating fine-pitch TSOT-23-6 SMD soldering from the main controller).

### 4. Keep switching-regulator EMI rules on the breakout and preserve sensor isolation on the carrier
- **Decision**: Maintain all `AP63300QWU-7` hot-loop rules (`C1` `< 2mm` from `U3` Pins 3–4, compact `SW` polygon, solid `B.Cu` ground plane with stitching vias, `≥ 1.5mm` copper pours for `VIN`/`+12V_PROT`/`SW`/`+5V_BUCK_MAIN`) on the slightly expanded breakout PCB (sized cleanly to fit `D1`, `D2`, `R3`, `C10`, `C11`, `TP_EN`, and `J1`). On the main controller carrier, position `J3` away from `POT_WIPER` (`GPIO 2`), `ENC_A`/`ENC_B` (`GPIO 6`/`5`), and `CADENCE` (`GPIO 4`), and route `+5V_MOTOR` at `≥ 1.5mm` width.

## Risks / Trade-offs

- **Breakout board size with through-hole diodes (`D1` DO-201AD, `D2` DO-41)**: Using the existing DigiKey through-hole Schottky MPNs (`1N5822RLG` and `1N5819-E3/54`) preserves 100% BOM reuse and hand-solderability at the expense of a slightly larger breakout outline (~`35mm × 28mm` vs. `28mm × 24mm`). -> Mitigation: Place `D1` and `D2` cleanly along the board perimeter away from the `U3`/`C1`/`L1` hot loop and leave generous courtyard clearance around `J3` on the carrier PCB.
- **Accidental `JP1` bridge with 4-pin breakout installed**: Bridging `JP1` while the 4-pin breakout is plugged in shorts `D2` (anode to cathode) — electrically safe (no destructive short, both rails sit at `5.0V`), but disables motor/logic brownout isolation. -> Mitigation: Leave `JP1` open by default (`SolderJumper-2_..._Open`) and silkscreen `"BRIDGE ONLY FOR 3-PIN REG"` next to `JP1`.
- **Reduced protection when using a 3-pin fallback regulator**: Standard 3-pin 12V-to-5V modules installed in Pins 1–3 with `JP1` bridged will not include `D1` reverse-polarity protection or `D2` motor/logic isolation unless provided by the chosen module (though `C5`–`C8` bulk/HF decoupling on the carrier still helps). -> Mitigation: Document this explicitly in `docs/hardware_design.md` and `README.md`.
- **Mechanical clearance on carrier PCB**: A vertical breakout module plugged into `J3` stands perpendicular to (or overlaps) the carrier PCB depending on whether straight or right-angle male pins are soldered to `J1`. -> Mitigation: Place `J3` near the board edge on the carrier PCB with silkscreen orientation marking (`PIN 1 = VIN`) and clear keepout space.
