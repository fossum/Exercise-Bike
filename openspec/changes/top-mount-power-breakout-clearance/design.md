# Design

## Context

See `proposal.md` for motivation. Currently on `echelon_ex5s_controller.kicad_pcb` (`70.0 mm × 55.0 mm`, `x = 100..170`, `y = 70..125`):
- `J3` (`1×4`, `2.54 mm`) is at `(126.5, 119.0)` with `rot = 180` (`Pin 1 = +12V_RAW` on the right at `x = 130.31`, `Pin 4 = +5V_LOGIC` on the left at `x = 122.69`).
- On `ap63300_5v_breakout.kicad_pcb` (`38.0 mm × 32.0 mm`, `x = 100..138`, `y = 100..132`), its `1×4` header `J1` is centered at `(115, 129)` (`15 mm` from the `VIN` edge, `23 mm` from the `VOUT_MCU` edge, `3 mm` from the bottom edge, and `29 mm` below the top edge).
- When plugged into the **top** of `J3` (components facing up, rotated `180°` to match `J3`), the breakout occupies approximately **`x = 103.5..141.5`, `y = 90.0..122.0`** on the top of the carrier PCB.
- In the current layout, several tall components sit inside or overlap that shadow:
  - `C5` (`470 µF` 25V radial, `8 mm` dia, `~11.5 mm` tall) at `(138.0, 116.5)`
  - `C6` (`470 µF` 25V radial, `8 mm` dia, `~11.5 mm` tall) at `(115.5, 116.5)`
  - `BZ1` (`PS1240P02BT`, `12.2 mm` dia, `~9.5 mm` tall) at `(106.5, 105.0)`
  - `U1` (`Seeed_XIAO_ESP32S3` at `(124.0, 83.5)`), whose lower edge (`y ≈ 94.0`) overlaps the top `4 mm` (`y = 90..94`) of the breakout shadow.

## Goals / Non-Goals

**Goals:**
- Allow `ap63300_5v_breakout` to plug directly into the **top** of `J3` using a standard `2.54 mm` female header, leaving the bottom of `echelon_ex5s_controller` flat for the original bike case.
- Keep `echelon_ex5s_controller` within its `70.0 mm × 55.0 mm` mechanical envelope and `H1`–`H4` mounting hole keepouts.
- Preserve short, low-impedance decoupling paths for `C5`/`C7` (`+5V_MOTOR`) and `C6`/`C8` (`+5V_LOGIC`) as well as analog/sensor trace isolation (`POT_WIPER`, `ENC_A`/`ENC_B`, `CADENCE`).

**Non-Goals:**
- Redesigning `ap63300_5v_breakout` (`38.0 mm × 32.0 mm` PCB remains unchanged so already-built breakout boards plug straight in).
- Integrating the buck regulator directly onto the carrier PCB.

## Decisions

1. **Keep `ap63300_5v_breakout` unchanged; clear the carrier PCB top-mount zone around `J3`.**
   - *Rationale:* The breakout board is already built and verified. Adjusting placement on the carrier PCB keeps full backward compatibility with the 4-pin breakout and 3-pin fallback (`JP1`).
   - *Alternatives considered:* Right-angle vertical mounting (`32 mm` tall) or a 4-wire jumper harness. Top-mount horizontal plug-in is cleaner mechanically and avoids loose wiring inside the case.

2. **Relocate `C5`, `C6`, and `BZ1` outside the `J3` breakout shadow (and shift `J3`/`U1` if needed for `y` clearance).**
   - *Approach:*
     - Move `J3` (and `JP1`) slightly toward the bottom edge if needed (e.g., `y ≈ 121.0`, still clear of the `y = 125` edge and `H3`/`H4` at `y = 121.5`) or shift `U1` slightly up/left (`y` toward `81`–`82`, clear of `70 mm` top edge) so the `32 mm` tall breakout (`y = 92..124`) clears `U1`'s socket/headers cleanly.
     - Relocate `C5` (`+5V_MOTOR`) to the right/lower-right region near `U2`/`Q1`/`D3` (outside `x = 103.5..141.5`, or above/right of the breakout) and `C6` (`+5V_LOGIC`) to the left/upper-left or lower-left clear of the breakout shadow (while keeping `C7`/`C8` 100 nF HF decoupling close to `U2`/`U1`, since low-profile ceramic caps fit easily under a female header).
     - Relocate `BZ1` out of `(106.5, 105.0)` (e.g., into the open area below `J2`/`R9` or left of `C6` outside the breakout footprint).
   - *Verification:* Add an `F.Fab` or `User.Comments` `38.0 mm × 32.0 mm` breakout courtyard outline anchored to `J3` on `echelon_ex5s_controller.kicad_pcb`, verify zero tall-component overlap, re-fill `GND` zones, and pass `kicad-cli pcb drc --schematic-parity` and `kicad-cli pcb render`.

## Risks / Trade-offs

- **Moving `C5`/`C6` slightly farther from `U2`/`U1`** → Mitigated by keeping the `100 nF` HF ceramic caps (`C7`, `C8`) immediately adjacent to `U2` `VM` and `U1` `5V` and routing `C5`/`C6` over wide (`≥ 1.5 mm`) copper pours with solid `B.Cu` ground return.
- **Tight `70 mm × 55 mm` carrier area** → Mitigated by mapping exact coordinates in KiCad and verifying clearance with `kicad-cli pcb render` before ordering the next board spin.
