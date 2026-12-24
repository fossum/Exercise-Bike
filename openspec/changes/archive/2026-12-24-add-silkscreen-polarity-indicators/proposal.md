# Proposal

## Why

Multiple polarized, directional, and Pin-1-keyed components on the Exercise-Bike PCBs currently lack clear front-silkscreen (`F.SilkS`) orientation indicators, increasing the risk of reverse-insertion errors during hand assembly and making post-solder visual inspection difficult:
- **Main controller (`echelon_ex5s_controller.kicad_pcb`)**:
  - Polarized electrolytic capacitors `C5` and `C6` (`470 µF`, `25 V`, `CP_Radial_D8.0mm_P3.50mm`) show only an unmarked circle on `F.SilkS` with no `+`/`-` polarity indicator.
  - Catch diode `D3` (`1N5819`, `DO-41`, rotated `180°`) has only a thin (`0.15 mm`) single internal bar on `F.SilkS` with no lead lines (unlike the local library's `0.25 mm` bar + lead lines).
  - Orientation-critical ICs/transistors/modules (`U1` `Seeed_XIAO_ESP32S3`, `U2` `Adafruit_TB6612`, `Q1` `SI4435DDY`, `Q2` `BSS138`) have only plain rectangles on `F.SilkS` with no Pin 1 / USB-C orientation marker.
  - Vertical pin headers (`J1`–`J5`) have plain rectangles on `F.SilkS` with no Pin 1 marker.
- **AP63300 5V buck breakout (`ap63300_5v_breakout.kicad_pcb`)**:
  - Schottky diodes `D1` (`1N5822RLG`, `DO-201AD`) and `D2` (`1N5819-E3/54`, `DO-41`, rotated `90°`) have **zero** `F.SilkS` graphics (no body outline, lead lines, or cathode band).
  - Buck IC `U3` (`AP63300QWU-7`, `TSOT-23-6`) has **zero** `F.SilkS` graphics (no body outline or Pin 1 marker).
  - Header `J1` (`Breakout_1x4`) has **zero** `F.SilkS` footprint outline or Pin 1 marker (only loose board-level text `VIN GND 5V MCU`).

## What Changes

- Require explicit, unambiguous front-silkscreen (`F.SilkS`) polarity, cathode, or Pin 1 orientation indicators on **every** polarized, directional, or Pin-1-keyed component across both PCBs and the local `Project_Footprints.pretty/` library:
  - **Polarized capacitors**: `C5`, `C6` (`470 µF` radial electrolytic on `echelon_ex5s_controller`) — add an external `+` polarity mark on the `Pad 1` (positive) side outside the `8.0 mm` body circle so it remains visible after soldering.
  - **Diodes**: `D3` (`echelon_ex5s_controller`); `D1`, `D2` (`ap63300_5v_breakout`) — add body outline, clearance-safe lead lines, and a prominent cathode band/bar (`>= 0.25 mm` stroke width) at the `Pad 1` (cathode) end.
  - **ICs, modules, and transistors**: `U1` (`Seeed_XIAO_ESP32S3` — Pin 1 dot + USB-C end mark), `U2` (`Adafruit_TB6612` — Pin 1 dot), `Q1` (`SOIC-8` — Pin 1 dot), `Q2` (`SOT-23` — Pin 1 dot) on `echelon_ex5s_controller`; `U3` (`TSOT-23-6` — body outline + Pin 1 dot) on `ap63300_5v_breakout`.
  - **Connectors / headers**: `J1`–`J5` on `echelon_ex5s_controller` and `J1` on `ap63300_5v_breakout` — add a Pin 1 marker (dot/triangle) on `F.SilkS` outside the header body near `Pad 1`.
- Explicitly document non-polarized/symmetric parts (`C1`, `C2A`, `C2B`, `C3`, `C4`, `C7`–`C12` ceramic capacitors, `R1`–`R9` resistors, `L1` shielded inductor, `BZ1` passive piezo buzzer, `JP1`, `H1`–`H4`, `TP1`–`TP3`) as excluded because they have no electrical polarity requirement (though `BZ1` may keep a Pin 1 note if desired).

## Capabilities

### New Capabilities
<!-- None; this extends existing PCB hardware specifications. -->

### Modified Capabilities
- `controller-pcb`: Require `F.SilkS` polarity, cathode, and Pin 1 orientation indicators on all polarized capacitors (`C5`, `C6`), diodes (`D3`), ICs/modules/transistors (`U1`, `U2`, `Q1`, `Q2`), and headers (`J1`–`J5`) on `echelon_ex5s_controller.kicad_pcb` and its local footprint library.
- `power-regulation`: Require `F.SilkS` cathode and Pin 1 orientation indicators on all diodes (`D1`, `D2`), the buck regulator IC (`U3`), and the `1×4` header (`J1`) on `ap63300_5v_breakout.kicad_pcb`.

## Impact

- Affected hardware files:
  - `hardware/echelon_ex5s_controller/Project_Footprints.pretty/` (`CP_Radial_D8.0mm_P3.50mm.kicad_mod`, `Seeed_XIAO_ESP32S3.kicad_mod`, `Adafruit_TB6612.kicad_mod`, `SOIC-8_3.9x4.9mm_P1.27mm.kicad_mod`, `SOT-23.kicad_mod`, `PinHeader_1x0{2,3,4,9}_P2.54mm_Vertical.kicad_mod`)
  - `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` (`C5`, `C6`, `D3`, `U1`, `U2`, `Q1`, `Q2`, `J1`–`J5`)
  - `hardware/ap63300_breakout/ap63300_5v_breakout.kicad_pcb` (`D1`, `D2`, `U3`, `J1`)
- Affected specs:
  - `openspec/specs/controller-pcb/spec.md`
  - `openspec/specs/power-regulation/spec.md`
- No electrical netlist, schematic connectivity, BOM, or firmware changes are required.
