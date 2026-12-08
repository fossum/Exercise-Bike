# Proposal

## Why

The controller carrier PCB needs to match the original exercise bike controller board's mechanical envelope (`70.0 mm × 55.0 mm`, `62.0 mm × 48.0 mm` mounting hole spacing, `2.5 mm` non-plated screw holes) so it drops directly onto the existing mounting bosses. Moving from `ESP32-C6-DevKitC-1` (`28 × 48 mm`) to a compact **Seeed Studio XIAO ESP32S3** (`21 × 17.8 mm`, 8 MB flash + 8 MB PSRAM) frees substantial carrier area for the switched 12V screen power stage and mounting-hole clearances while avoiding the 4 MB flash constraint (~74% full on XIAO ESP32C6) and adding a dedicated 2-pin Frame Status LED header (`J5`) + `100 Ω` series resistor (`R8`).

## What Changes

- **Mechanical Envelope & Mounting Holes (`hardware/echelon_ex5s_controller/`)**:
  - Resize `Edge.Cuts` to `70.0 mm × 55.0 mm`.
  - Add four `2.5 mm` non-plated (`NPTH`) mounting holes (`H1`–`H4`) on a `62.0 mm × 48.0 mm` pattern (`4.0 mm` from the `55.0 mm` edges, `3.5 mm` from the `70.0 mm` edges).
- **MCU Upgrade & Pin-Compatible XIAO Footprint**:
  - Replace `U1` (`ESP32-C6-DevKitC-1`) with **Seeed Studio XIAO ESP32S3** (`113991114`, 8 MB flash + 8 MB PSRAM, U.FL external antenna, pin-compatible with XIAO ESP32C6).
  - Map `D7`/`GPIO 44` (`SCREEN_PWR_PIN`) to the switched 12V stage (`J4`, `Q1`, `Q2`, `R4`–`R7`, `C12`, `D3`) and leave `D6`/`GPIO 43` (UART0 TX) unconnected.
- **Frame Status LED Header (`J5` + `R8`)**:
  - Add `J5` (`1×02`, `2.54 mm`, Pin 1 `GND`, Pin 2 `FRAME_LED_ANODE`) and `R8` (`100 Ω`, 1/4W axial) driven by `D1`/`GPIO 2` (`FRAME_LED_PIN`).
- **Firmware & PlatformIO (`include/pins.h`, `platformio.ini`)**:
  - Add `#if defined(ARDUINO_XIAO_ESP32S3)` and `#elif defined(ARDUINO_XIAO_ESP32C6)` pin mappings in `include/pins.h` while preserving `ESP32-C6-DevKitC-1` as fallback.
  - Set `seeed_xiao_esp32s3` (`default_8MB.csv`) as `default_envs` in `platformio.ini`, with `seeed_xiao_esp32s3-ota`, `seeed_xiao_esp32c6`, and `seeed_xiao_esp32c6-ota` environments.
- **Documentation, BOM & Specs**:
  - Update `hardware/BOM.csv`, `docs/hardware_design.md`, `docs/pinouts.md`, and `openspec/specs/controller-pcb/spec.md`.

## Capabilities

### Modified Capabilities
- `controller-pcb`: `70.0 mm × 55.0 mm` outline, `62.0 mm × 48.0 mm` `2.5 mm` NPTH mounting holes (`H1`–`H4`), `Seeed_XIAO_ESP32S3` (`U1`) pinout, `J5` + `R8` (`100 Ω`) Frame Status LED header, and `D7`/`GPIO 44` switched 12V screen power integration.
