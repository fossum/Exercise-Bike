# Tasks

- [x] 1.1 Add `Seeed_XIAO_ESP32S3`, `R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal`, and `MountingHole_2.5mm` footprints under `hardware/echelon_ex5s_controller/Project_Footprints.pretty/`.
- [x] 1.2 Update `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_sch` for `U1` (`Seeed_XIAO_ESP32S3`), `J5` + `R8` (`100 Ω`), `H1`–`H4`, and `D7`/`GPIO 44` (`SCREEN_PWR`), preserving the switched 12V stage (`J4`, `Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`).
- [x] 1.3 Generate `hardware/echelon_ex5s_controller/echelon_ex5s_controller.kicad_pcb` (`70.0 × 55.0 mm`, `62.0 × 48.0 mm` `2.5 mm` NPTH holes, 26 footprints, 21 routed nets, 0 courtyard overlaps, 0 DRC errors).
- [x] 1.4 Update `include/pins.h` and `platformio.ini` with `seeed_xiao_esp32s3` (`default_8MB.csv`) as default target while preserving `seeed_xiao_esp32c6` and `esp32-c6-devkitc-1`.
- [x] 1.5 Update `hardware/BOM.csv`, `docs/hardware_design.md`, `docs/pinouts.md`, and `openspec/specs/controller-pcb/spec.md`.
- [x] 1.6 Verify `pio run -e seeed_xiao_esp32s3` (OTA enabled: 35.4% flash, 16.8% RAM) and `pio test -e native` (46/46 passed).
