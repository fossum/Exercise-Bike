# controller-pcb Delta Specification

## ADDED Requirements

### Requirement: Mechanical outline and mounting holes matching the original board
The controller carrier PCB SHALL measure `70.0 mm × 55.0 mm` edge-to-edge and include four non-plated through-hole (`NPTH`) mounting holes (`H1`–`H4`) with `2.5 mm` drill diameter spaced `62.0 mm` apart along the long (`70.0 mm`) side and `48.0 mm` apart along the short (`55.0 mm`) side (`4.0 mm` inset from the `55.0 mm` edges, `3.5 mm` inset from the `70.0 mm` edges), with copper traces and component courtyards kept clear of the screw-head keepout zones.

## MODIFIED Requirements

### Requirement: Seeed Studio XIAO ESP32S3 GPIO assignment
The controller PCB SHALL route `Seeed_XIAO_ESP32S3` (`U1`) signals to match the `ARDUINO_XIAO_ESP32S3` firmware pin contract in `include/pins.h`: `D0`/`GPIO 1` (`CADENCE`), `D1`/`GPIO 2` (`FRAME_LED` via `R8` `100 Ω`), `D2`/`GPIO 3` (`POT_WIPER`), `D3`/`GPIO 4` (`PIN_PWM`), `D4`/`GPIO 5` (`ENC_A`), `D5`/`GPIO 6` (`ENC_B`), `D7`/`GPIO 44` (`SCREEN_PWR`), `D8`/`GPIO 7` (`PIN_AIN2`), `D9`/`GPIO 8` (`PIN_AIN1`), and `D10`/`GPIO 9` (`PIN_STBY`), and SHALL leave `D6`/`GPIO 43` (UART0 TX) unconnected.

### Requirement: Bike harness and peripheral connectors
Added `J5` (`1x02`, `2.54 mm`) for the frame status LED (`GND` cathode Pin 1, `FRAME_LED_ANODE` Pin 2 driven through `R8` = `100 Ω`).
