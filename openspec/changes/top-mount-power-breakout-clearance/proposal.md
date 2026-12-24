# Proposal

## Why

The `ap63300_5v_breakout` 5 V power supply board currently mounts on the bottom side of the `echelon_ex5s_controller` carrier PCB, which prevents the controller from sitting flat when reinstalled in the original Echelon EX5S case. Flipping the breakout to plug into `J3` on the top side fails mechanically because tall through-hole components—especially the `470 µF` electrolytic bulk capacitors `C5` and `C6` (and adjacent tall parts/headers)—sit directly inside the breakout's `38.0 mm × 32.0 mm` footprint shadow.

## What Changes

- Define a top-side mechanical keepout / clearance zone on `echelon_ex5s_controller` over the `J3` regulator socket corresponding to the `ap63300_5v_breakout` board's `38.0 mm × 32.0 mm` envelope so the breakout plugs directly into the top of `J3` without bottom-side protrusion.
- Relocate tall through-hole components (`C5`, `C6`, and any other interfering tall components such as `BZ1` or `U1` overlap) outside the `J3` top-mount breakout shadow (or replace/orient them within the available vertical clearance) while preserving `+5V_MOTOR` and `+5V_LOGIC` decoupling performance and `U1`/`U2` routing.
- Update the `controller-pcb` specification and carrier PCB layout/documentation to enforce top-mount breakout clearance and flat bottom-side case mounting.

## Capabilities

### New Capabilities
- None.

### Modified Capabilities
- `controller-pcb`: Add top-side mechanical clearance requirements around `J3` so the `ap63300_5v_breakout` module mounts on the top side without colliding with `C5`, `C6`, or adjacent tall components, keeping the bottom of the carrier PCB clear for the original case.

## Impact

- **Hardware PCB:** `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` (component placement and trace routing for `C5`, `C6`, `C7`–`C9`, `BZ1`, and/or `J3` clearance).
- **Documentation / Specs:** `openspec/specs/controller-pcb/spec.md`, `docs/hardware_design.md` (if mounting notes are updated).
- **Firmware:** None.
