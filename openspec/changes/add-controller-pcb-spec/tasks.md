# Tasks

## 1. Custom Footprints & Pad Alignment (`pcb/Project_Footprints.pretty/`)

- [ ] 1.1 Reconcile and verify `pcb/Project_Footprints.pretty/` footprints after resolving merge conflicts: confirm `PinHeader_1x09_P2.54mm_Vertical.kicad_mod` and `PinHeader_1x03_P2.54mm_Vertical.kicad_mod` are present, `Adafruit_TB6612.kicad_mod` maps pad `9` to the physical `STBY` pin, and `ESP32-C6-DevKitC-1.kicad_mod` maps pad `12` to the physical `GPIO 20` (`AIN1`) pin (cross-checking all pad coordinates against module datasheets).

## 2. Schematic Pinout & Net Alignment (`pcb/echelon_ex5s_controller.kicad_sch`)

- [ ] 2.1 Resolve merge conflicts and verify the `U2` (`ESP32-C6-DevKitC-1`) symbol, connector symbols (`J1` 9-pin bike harness, `J2` 3-pin encoder), and global labels in `pcb/echelon_ex5s_controller.kicad_sch` match `include/pins.h` (`GPIO 2`=`POT_WIPER`, `GPIO 4`=`CADENCE`, `GPIO 5`=`ENC_B`, `GPIO 6`=`ENC_A`, `GPIO 7`=`STBY`, `GPIO 19`=`AIN2`, `GPIO 20`=`AIN1`, `GPIO 21`=`PWMA`), leaving `GPIO 8`, `GPIO 12`, and `GPIO 13` unconnected.
- [ ] 2.2 Verify the `STBY` pin/net connection on `U3` (`Adafruit_TB6612`, pin `9`) in `pcb/echelon_ex5s_controller.kicad_sch` is driven by `GPIO 7` (`STBY`), and run KiCad Electrical Rules Check (ERC) with zero unresolved errors.

## 3. PCB Layout & Verification (`pcb/echelon_ex5s_controller.kicad_pcb`)

- [ ] 3.1 Resolve merge conflicts in `pcb/echelon_ex5s_controller.kicad_pcb` and update from the finalized schematic netlist, verifying all footprints (`U1`–`U3`, `J1`–`J2`, `C1`–`C3`) and power/signal nets (`+12V`, `+5V`, `+3V3`, `GND`, `AIN1`, `AIN2`, `PWMA`, `STBY`, `POT_WIPER`, `ENC_A`, `ENC_B`, `CADENCE`, `MOT_RED`, `MOT_BLK`) are routed with zero KiCad Design Rules Check (DRC) errors.
- [ ] 3.2 Cross-check `docs/pinouts.md` connector pin tables (`J1`–`J2`, 9-pin bike harness & 3-pin encoder) against the finalized KiCad schematic and PCB netlist to confirm 100% alignment.
