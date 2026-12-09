# Proposal

## Why

Uploading a compiled firmware binary currently requires re-invoking PlatformIO (`pio run -t upload`), which runs build dependency checks and cannot directly flash an arbitrary `.bin` file (such as a release or archived build), while wireless OTA uploads also require manually activating OTA mode through a separate BLE client app before running `espota`. A dedicated host upload script streamlines both Wi-Fi OTA and USB serial flashing of compiled firmware binaries from a single command.

## What Changes

- Add a cross-platform Python 3 CLI script (`scripts/upload_firmware.py`) that uploads an already-compiled firmware binary without triggering a rebuild.
- Default the firmware path to `<repo_root>/.pio/build/<env>/firmware.bin` (`esp32-c6-devkitc-1` by default) while allowing an explicit firmware file path as an optional positional CLI argument.
- Support both Wi-Fi OTA (`espota`) and USB serial (`esptool`) upload transports via `--method {ota,usb}` (default `ota`), including optional `--full-flash` for USB flashing of PlatformIO bootloader/partition images alongside the application binary and `--dry-run` for command inspection.
- For Wi-Fi OTA uploads, automatically trigger BLE OTA mode on `ECHEX-5s-109843` (`e5c4e100-45f2-11e7-9598-0800200c9a66`), wait for `READY <ip> <hostname>.local:<port>`, and disconnect BLE before invoking `espota`, with a `--skip-ble` flag when the device is already in `READY` mode.
- Add `scripts/requirements-upload.txt` for the optional `bleak` BLE dependency, Python unit tests in `test/test_upload_firmware.py`, and usage documentation in `README.md` and `docs/wifi-ota.md`.

## Capabilities

### New Capabilities
- `firmware-upload-script`: Host-side CLI workflow to resolve/validate compiled firmware binaries, optionally trigger BLE OTA mode, and upload firmware to the ESP32-C6 over Wi-Fi (`espota`) or USB serial (`esptool`).

### Modified Capabilities
<!-- No existing firmware or BLE capabilities are modified. -->

## Impact

- **New host tooling**: `scripts/upload_firmware.py`, `scripts/requirements-upload.txt`, and `test/test_upload_firmware.py`.
- **Documentation**: `README.md` and `docs/wifi-ota.md` updated with script usage examples.
- **External/optional host dependencies**: Python 3 standard library plus `espota.py` (from PlatformIO Arduino ESP32 tools), `esptool` (for USB mode), and `bleak` (required only for automatic BLE OTA triggering when `--skip-ble` is not used).
- **Firmware impact**: None; `src/`, `include/`, `platformio.ini`, and existing `test/test_*` C++ suites are unchanged.
