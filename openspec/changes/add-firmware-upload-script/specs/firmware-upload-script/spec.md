# Spec Delta

## Purpose

Provides a cross-platform host CLI script to validate and upload compiled ESP32-C6 firmware binaries from the default PlatformIO build output or a user-specified file over Wi-Fi OTA or USB serial.

## ADDED Requirements

### Requirement: Firmware path resolution and validation
The upload script SHALL accept an optional positional firmware file path, default to `<repo_root>/.pio/build/<env>/firmware.bin` (with `--env` defaulting to `esp32-c6-devkitc-1`), and validate that the resolved path exists as a non-empty regular file before attempting any upload.

#### Scenario: Defaulting to the PlatformIO compile location
- **WHEN** the script is invoked without a positional firmware file path from any working directory
- **THEN** it resolves the firmware path to `<repo_root>/.pio/build/esp32-c6-devkitc-1/firmware.bin` (or `<env>` if `--env` is provided)

#### Scenario: Using a firmware file specified on the command line
- **WHEN** the script is invoked with a positional firmware file path argument
- **THEN** it resolves and validates that user-specified file instead of the default PlatformIO build output

#### Scenario: Rejecting missing, directory, or empty firmware files
- **WHEN** the resolved firmware path does not exist, points to a directory, or is 0 bytes
- **THEN** the script exits with a non-zero status and prints an actionable error without connecting over BLE or flashing

### Requirement: Upload transport selection
The upload script SHALL support both Wi-Fi OTA (`ota`) and USB serial (`usb`) upload transports via `--method {ota,usb}`, defaulting to `ota`.

#### Scenario: Selecting Wi-Fi OTA by default or explicitly
- **WHEN** the script is invoked without `--method` or with `--method ota`
- **THEN** it executes the Wi-Fi OTA upload workflow

#### Scenario: Selecting USB serial upload
- **WHEN** the script is invoked with `--method usb`
- **THEN** it executes the USB serial upload workflow without attempting BLE discovery or `espota`

### Requirement: Automatic BLE OTA triggering and skip option
In `ota` mode without `--skip-ble`, the script SHALL connect via BLE to `ECHEX-5s-109843` (overridable with `--ble-name` or `--ble-address`), subscribe to Status (`e5c4e102-45f2-11e7-9598-0800200c9a66`), write `0x01` to Control (`e5c4e101-45f2-11e7-9598-0800200c9a66`) unless already `READY`, wait for `READY <ip> <hostname>.local:<port>`, and disconnect BLE before uploading.

#### Scenario: Triggering OTA mode from IDLE and deriving upload target
- **WHEN** `--method ota` runs without `--skip-ble` and the BLE Status reports `IDLE` before transitioning to `READY 192.168.1.50 exercise-bike.local:3232`
- **THEN** the script writes `0x01` to Control, waits for `READY`, disconnects BLE, and defaults the upload target to `192.168.1.50` port `3232` unless `--host` or `--port` was explicitly supplied

#### Scenario: Reusing an already READY BLE OTA session
- **WHEN** `--method ota` runs without `--skip-ble` and the initial Status read already reports `READY <ip> <hostname>.local:<port>`
- **THEN** the script uses the reported IP and port without sending another start command and disconnects BLE before uploading

#### Scenario: Skipping BLE triggering with --skip-ble
- **WHEN** `--method ota` is invoked with `--skip-ble`
- **THEN** the script bypasses BLE scanning and connection and targets `--host` (default `exercise-bike.local`) and `--port` (default `3232`) directly

#### Scenario: Failing cleanly on BLE error, timeout, or missing BLE dependency
- **WHEN** BLE Status reports `ERROR <reason>`, `READY` is not reached before timeout, the target device is not found, or the optional BLE library is unavailable
- **THEN** the script disconnects BLE (if connected), exits non-zero with a clear diagnostic message (including install and `--skip-ble` guidance when the BLE library is missing), and does not start `espota`

### Requirement: Wi-Fi OTA upload execution via espota
In `ota` mode, the script SHALL locate `espota.py` (via `--espota`, `PATH`, or PlatformIO package directories) and invoke it unauthenticated with the resolved host, port, and firmware file while streaming progress and propagating its exit code.

#### Scenario: Uploading firmware over Wi-Fi OTA
- **WHEN** the target host, port, validated firmware file, and `espota.py` are resolved
- **THEN** the script executes `espota.py` with `-i <host> -p <port> -f <firmware>` (without password flags) and exits with the subprocess return code

#### Scenario: Reporting missing espota tool
- **WHEN** `espota.py` cannot be found in `--espota`, `PATH`, or PlatformIO packages
- **THEN** the script exits non-zero with instructions on how to install PlatformIO's Arduino ESP32 tools or pass `--espota`

### Requirement: USB serial upload execution via esptool
In `usb` mode, the script SHALL locate `esptool` (via `--esptool`, `python3 -m esptool`, `PATH`, or PlatformIO `tool-esptoolpy`), flash the firmware binary to `esp32c6` at `0x10000` (with optional `--serial-port` and `--baud`), and support `--full-flash` for flashing bootloader, partition table, and `boot_app0.bin` alongside the app.

#### Scenario: Flashing application firmware only over USB serial
- **WHEN** `--method usb` runs without `--full-flash`
- **THEN** the script invokes `esptool` targeting `--chip esp32c6` (`--baud` default `460800`, and `--port` if `--serial-port` is given) to write `<firmware>` at offset `0x10000`

#### Scenario: Full-flash of PlatformIO boot images and application over USB serial
- **WHEN** `--method usb --full-flash` runs with sibling `bootloader.bin`, `partitions.bin`, and PlatformIO `boot_app0.bin` available
- **THEN** the script invokes `esptool` to write `bootloader.bin` at `0x0000`, `partitions.bin` at `0x8000`, `boot_app0.bin` at `0xe000`, and `<firmware>` at `0x10000`

#### Scenario: Failing clearly when --full-flash companion images are missing
- **WHEN** `--method usb --full-flash` is used with a standalone firmware file lacking `bootloader.bin`, `partitions.bin`, or `boot_app0.bin`
- **THEN** the script exits non-zero naming the missing image(s) before invoking `esptool`

### Requirement: Dry-run command inspection
The upload script SHALL support `--dry-run` to validate inputs and tool discovery, print the resolved firmware path, target endpoint or serial settings, and exact upload command without performing BLE operations or flashing, and exit `0`.

#### Scenario: Inspecting an OTA or USB upload command with --dry-run
- **WHEN** the script is invoked with `--dry-run` and valid firmware and upload tool paths
- **THEN** it prints the resolved firmware path and exact upload command without connecting over BLE or flashing the device, and exits `0`
