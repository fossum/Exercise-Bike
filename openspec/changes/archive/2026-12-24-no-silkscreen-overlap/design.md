# Design

## Context

See `proposal.md` for motivation. KiCad DRC (`kicad-cli pcb drc`) currently reports 4 `silk_overlap` warnings on `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb`:

1. `J3` Reference (`(129.11, 124.20)`) vs `1:VIN 2:GND 3:5V 4:MCU` (`(132.31, 124.10)`) — `0.0914 mm`
2. `C6` Reference (`(109.50, 110.60)`) vs `BZ1` silkscreen circle (`(106.50, 104.50)`) — `0.0438 mm`
3. `12V SCR +/-` (`(159.00, 117.20)`) vs `12V BYPASS` (`(162.80, 117.20)`) — `0.0000 mm`
4. `JP2` Reference (`(159.00, 112.80)`) vs `C5` silkscreen circle (`(156.50, 108.50)`) — `0.0331 mm`

## Goals / Non-Goals

**Goals:**
- Achieve `0` `silk_overlap` DRC violations on `echelon_ex5s_controller.kicad_pcb` (`>= 0.10 mm` silkscreen-to-silkscreen clearance).
- Keep all labels legible and unambiguously associated with their respective footprints.

**Non-Goals:**
- Moving any component footprints, copper pads, or traces.
- Changing `silk_over_copper` (solder-mask-clipped silkscreen) unless needed for legibility.

## Decisions

1. **`J3` Reference vs `1:VIN 2:GND 3:5V 4:MCU`:** Move `J3`'s `Reference` property above the `J3` outline (or to the left/right clear of the `1:VIN 2:GND 3:5V 4:MCU` pinout bar below `J3`) so the pinout bar stays directly beneath the 4 pins without collision.
2. **`C6` Reference vs `BZ1`:** Move `C6`'s `Reference` property below or to the right/left of `C6`'s `8.0 mm` circle (away from `BZ1`'s circle at `(106.5, 104.5)` and away from `C6`'s `+` polarity mark).
3. **`12V BYPASS` vs `12V SCR +/-` and `JP2` Reference vs `C5`:**
   - Place `JP2`'s `Reference` property to the right of `JP2` (around `x = 162.5, y = 115.0`) or below/above clear of `C5`.
   - Place `12V BYPASS` above `JP2` (or to the right of `JP2`) and keep `12V SCR +/-` directly above `J4` so the two labels are vertically separated and unambiguously tied to `JP2` and `J4` respectively.

## Risks / Trade-offs

- [Moving silkscreen text near exposed pads] → Verify after edits with `kicad-cli pcb drc` (`0` `silk_overlap`) and `kicad-cli pcb render --side top` so solder mask does not clip critical characters.
