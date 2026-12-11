#!/usr/bin/env python3
"""Cross-platform host CLI to upload compiled ESP32-C6 firmware over Wi-Fi OTA or USB serial."""

from __future__ import annotations

import argparse
import asyncio
import importlib.util
import os
import re
import shlex
import shutil
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Optional, Sequence

REPO_ROOT = Path(__file__).resolve().parent.parent

DEFAULT_ENV = "esp32-c6-devkitc-1"
DEFAULT_METHOD = "ota"
DEFAULT_HOST = "exercise-bike.local"
DEFAULT_PORT = 3232
DEFAULT_BLE_NAME = "ECHEX-5s-109843"
DEFAULT_BLE_TIMEOUT = 45.0
DEFAULT_BAUD = 460800

OTA_SERVICE_UUID = "e5c4e100-45f2-11e7-9598-0800200c9a66"
OTA_CONTROL_UUID = "e5c4e101-45f2-11e7-9598-0800200c9a66"
OTA_STATUS_UUID = "e5c4e102-45f2-11e7-9598-0800200c9a66"

_READY_RE = re.compile(r"^READY\s+(\S+)\s+(\S+):(\d+)$")
_ERROR_RE = re.compile(r"^ERROR\s+(.+)$")
_IDLE_ERR_RE = re.compile(r"^IDLE\s+\(err:\s*(.+)\)$")


class UploadError(RuntimeError):
    """Actionable error raised during firmware validation, discovery, or BLE triggering."""


@dataclass(frozen=True)
class OtaStatus:
    state: str
    ip: Optional[str] = None
    hostname: Optional[str] = None
    port: Optional[int] = None
    error: Optional[str] = None
    raw: str = ""


def parse_args(argv: Optional[Sequence[str]] = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Upload a compiled ESP32-C6 firmware .bin via Wi-Fi OTA (with optional BLE trigger) or USB serial."
    )
    parser.add_argument(
        "firmware",
        nargs="?",
        default=None,
        help=f"Path to firmware .bin (default: <repo_root>/.pio/build/<env>/firmware.bin, env={DEFAULT_ENV})",
    )
    parser.add_argument(
        "--env",
        default=DEFAULT_ENV,
        help=f"PlatformIO build environment used when firmware is omitted (default: {DEFAULT_ENV})",
    )
    parser.add_argument(
        "--method",
        choices=("ota", "usb"),
        default=DEFAULT_METHOD,
        help=f"Upload transport (default: {DEFAULT_METHOD})",
    )
    parser.add_argument(
        "--host",
        default=None,
        help=f"OTA target IP or hostname (default: BLE-reported IP, or {DEFAULT_HOST} with --skip-ble)",
    )
    parser.add_argument(
        "--port",
        type=int,
        default=None,
        help=f"OTA port (default: BLE-reported port, or {DEFAULT_PORT} with --skip-ble)",
    )
    parser.add_argument(
        "--skip-ble",
        action="store_true",
        help="Skip BLE OTA triggering and connect directly to --host/--port",
    )
    parser.add_argument(
        "--ble-name",
        default=DEFAULT_BLE_NAME,
        help=f"BLE advertised device name to scan for (default: {DEFAULT_BLE_NAME})",
    )
    parser.add_argument(
        "--ble-address",
        default=None,
        help="Optional BLE MAC/UUID address (skips name scan when provided)",
    )
    parser.add_argument(
        "--ble-timeout",
        type=float,
        default=DEFAULT_BLE_TIMEOUT,
        help=f"Timeout in seconds waiting for BLE connect and READY status (default: {DEFAULT_BLE_TIMEOUT})",
    )
    parser.add_argument(
        "--serial-port",
        default=None,
        help="Serial port for --method usb (e.g. /dev/ttyACM0, COM3; default: esptool auto-detect)",
    )
    parser.add_argument(
        "--baud",
        type=int,
        default=DEFAULT_BAUD,
        help=f"Serial baud rate for --method usb (default: {DEFAULT_BAUD})",
    )
    parser.add_argument(
        "--full-flash",
        action="store_true",
        help="In usb mode, also flash bootloader.bin, partitions.bin, and boot_app0.bin",
    )
    parser.add_argument(
        "--espota",
        default=None,
        help="Explicit path to espota.py",
    )
    parser.add_argument(
        "--esptool",
        default=None,
        help="Explicit path to esptool or esptool.py",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="Validate inputs/tools and print resolved target and upload command without BLE or flashing",
    )
    return parser.parse_args(argv)


def resolve_firmware_path(
    firmware_arg: Optional[str],
    env: str = DEFAULT_ENV,
    repo_root: Path = REPO_ROOT,
) -> Path:
    if firmware_arg is None:
        return (repo_root / ".pio" / "build" / env / "firmware.bin").resolve()
    return Path(firmware_arg).expanduser().resolve()


def validate_firmware_file(path: Path) -> None:
    if not path.exists():
        raise UploadError(f"Firmware file not found: {path}")
    if not path.is_file():
        raise UploadError(f"Firmware path is not a regular file: {path}")
    if path.stat().st_size <= 0:
        raise UploadError(f"Firmware file is empty (0 bytes): {path}")


def get_platformio_core_dir(environ: Optional[dict[str, str]] = None) -> Path:
    env_map = environ if environ is not None else os.environ
    override = env_map.get("PLATFORMIO_CORE_DIR")
    if override:
        return Path(override).expanduser()
    return Path.home() / ".platformio"


def discover_espota(
    explicit_path: Optional[str] = None,
    pio_core_dir: Optional[Path] = None,
    which_fn: Callable[[str], Optional[str]] = shutil.which,
) -> Path:
    if explicit_path is not None:
        path = Path(explicit_path).expanduser().resolve()
        if not path.is_file():
            raise UploadError(f"Specified espota.py not found: {path}")
        return path

    on_path = which_fn("espota.py")
    if on_path:
        return Path(on_path).resolve()

    core_dir = pio_core_dir if pio_core_dir is not None else get_platformio_core_dir()
    packages_dir = core_dir / "packages"
    if packages_dir.is_dir():
        for candidate in sorted(packages_dir.glob("framework-arduinoespressif32*/tools/espota.py")):
            if candidate.is_file():
                return candidate.resolve()

    raise UploadError(
        "Could not locate espota.py. Install PlatformIO's Espressif 32 Arduino tools or pass --espota <path>."
    )


def _command_for_tool_path(path: Path, python_executable: str) -> list[str]:
    if path.suffix.lower() == ".py":
        return [python_executable, str(path)]
    return [str(path)]


def discover_esptool(
    explicit_path: Optional[str] = None,
    pio_core_dir: Optional[Path] = None,
    which_fn: Callable[[str], Optional[str]] = shutil.which,
    find_spec_fn: Callable[[str], object] = importlib.util.find_spec,
    python_executable: str = sys.executable,
) -> list[str]:
    if explicit_path is not None:
        path = Path(explicit_path).expanduser().resolve()
        if not path.is_file():
            raise UploadError(f"Specified esptool not found: {path}")
        return _command_for_tool_path(path, python_executable)

    if find_spec_fn("esptool") is not None:
        return [python_executable, "-m", "esptool"]

    for name in ("esptool.py", "esptool"):
        on_path = which_fn(name)
        if on_path:
            return _command_for_tool_path(Path(on_path).resolve(), python_executable)

    core_dir = pio_core_dir if pio_core_dir is not None else get_platformio_core_dir()
    packages_dir = core_dir / "packages"
    if packages_dir.is_dir():
        for pattern in ("tool-esptoolpy*/esptool.py", "tool-esptool*/esptool.py", "tool-esptool*/esptool.exe", "tool-esptool*/esptool"):
            for candidate in sorted(packages_dir.glob(pattern)):
                if candidate.is_file():
                    return _command_for_tool_path(candidate.resolve(), python_executable)

    raise UploadError(
        "Could not locate esptool. Install esptool (`pip install esptool`), "
        "PlatformIO's tool-esptool / tool-esptoolpy, or pass --esptool <path>."
    )


def discover_boot_app0(pio_core_dir: Optional[Path] = None) -> Optional[Path]:
    core_dir = pio_core_dir if pio_core_dir is not None else get_platformio_core_dir()
    packages_dir = core_dir / "packages"
    if packages_dir.is_dir():
        for candidate in sorted(
            packages_dir.glob("framework-arduinoespressif32*/tools/partitions/boot_app0.bin")
        ):
            if candidate.is_file():
                return candidate.resolve()
    return None


def parse_ota_status(raw: str) -> OtaStatus:
    text = raw.strip()
    if not text:
        return OtaStatus(state="UNKNOWN", raw=raw)

    ready_match = _READY_RE.match(text)
    if ready_match:
        return OtaStatus(
            state="READY",
            ip=ready_match.group(1),
            hostname=ready_match.group(2),
            port=int(ready_match.group(3)),
            raw=text,
        )

    err_match = _ERROR_RE.match(text)
    if err_match:
        return OtaStatus(state="ERROR", error=err_match.group(1).strip(), raw=text)

    idle_err_match = _IDLE_ERR_RE.match(text)
    if idle_err_match:
        return OtaStatus(state="ERROR", error=idle_err_match.group(1).strip(), raw=text)

    if text == "IDLE":
        return OtaStatus(state="IDLE", raw=text)
    if text == "CONNECTING":
        return OtaStatus(state="CONNECTING", raw=text)
    if text.startswith("UPDATING"):
        return OtaStatus(state="UPDATING", raw=text)

    return OtaStatus(state="UNKNOWN", raw=text)


def resolve_ota_target(
    cli_host: Optional[str],
    cli_port: Optional[int],
    ble_status: Optional[OtaStatus] = None,
) -> tuple[str, int]:
    host = cli_host or (ble_status.ip if ble_status and ble_status.ip else DEFAULT_HOST)
    port = (
        cli_port
        if cli_port is not None
        else (ble_status.port if ble_status and ble_status.port is not None else DEFAULT_PORT)
    )
    if not (1 <= port <= 65535):
        raise UploadError(f"Invalid OTA port: {port} (must be 1..65535)")
    return host, port


async def trigger_ble_ota(
    ble_name: str = DEFAULT_BLE_NAME,
    ble_address: Optional[str] = None,
    ble_timeout: float = DEFAULT_BLE_TIMEOUT,
) -> OtaStatus:
    try:
        from bleak import BleakClient, BleakScanner
    except ImportError as exc:
        raise UploadError(
            "Automatic BLE OTA triggering requires 'bleak'. Install it with "
            "`pip install -r scripts/requirements-upload.txt` or pass --skip-ble if OTA mode is already active."
        ) from exc

    if ble_timeout <= 0:
        raise UploadError(f"Invalid --ble-timeout: {ble_timeout} (must be > 0)")

    if ble_address:
        device = await BleakScanner.find_device_by_address(ble_address, timeout=ble_timeout)
        target_desc = ble_address
    else:
        device = await BleakScanner.find_device_by_name(ble_name, timeout=ble_timeout)
        target_desc = ble_name

    if device is None:
        raise UploadError(
            f"BLE device '{target_desc}' not found within {ble_timeout:.1f}s. "
            "Ensure the bike is powered on and not already connected at max BLE clients, or use --skip-ble."
        )

    loop = asyncio.get_running_loop()
    ready_event = asyncio.Event()
    result_status: Optional[OtaStatus] = None
    terminal_error: Optional[str] = None

    def handle_status(raw_bytes: bytes | bytearray) -> None:
        nonlocal result_status, terminal_error
        text = bytes(raw_bytes).decode("utf-8", errors="replace")
        parsed = parse_ota_status(text)
        print(f"[BLE OTA Status] {parsed.raw}")
        if parsed.state == "READY":
            result_status = parsed
            ready_event.set()
        elif parsed.state == "ERROR":
            terminal_error = parsed.error or parsed.raw
            ready_event.set()

    def on_notify(_sender: object, data: bytearray) -> None:
        loop.call_soon_threadsafe(handle_status, bytes(data))

    async with BleakClient(device, timeout=ble_timeout) as client:
        await client.start_notify(OTA_STATUS_UUID, on_notify)
        try:
            initial_raw = await client.read_gatt_char(OTA_STATUS_UUID)
            handle_status(initial_raw)
            if terminal_error is not None:
                raise UploadError(f"Device reported OTA error: {terminal_error}")
            if result_status is not None:
                return result_status

            try:
                await client.write_gatt_char(OTA_CONTROL_UUID, b"\x01", response=True)
            except Exception:
                await client.write_gatt_char(OTA_CONTROL_UUID, b"\x01", response=False)

            deadline = time.monotonic() + ble_timeout
            while not ready_event.is_set():
                remaining = deadline - time.monotonic()
                if remaining <= 0:
                    raise UploadError(
                        f"Timed out after {ble_timeout:.1f}s waiting for BLE OTA READY status."
                    )
                try:
                    await asyncio.wait_for(ready_event.wait(), timeout=min(1.0, remaining))
                except asyncio.TimeoutError:
                    polled_raw = await client.read_gatt_char(OTA_STATUS_UUID)
                    handle_status(polled_raw)

            if terminal_error is not None:
                raise UploadError(f"Device reported OTA error: {terminal_error}")
            if result_status is None:
                raise UploadError("BLE OTA finished without a READY status.")
            return result_status
        finally:
            try:
                await client.stop_notify(OTA_STATUS_UUID)
            except Exception:
                pass


def build_ota_command(
    espota_path: Path,
    host: str,
    port: int,
    firmware_path: Path,
    python_executable: str = sys.executable,
) -> list[str]:
    return [
        python_executable,
        str(espota_path),
        "-i",
        host,
        "-p",
        str(port),
        "-f",
        str(firmware_path),
    ]


def build_usb_command(
    esptool_cmd: Sequence[str],
    firmware_path: Path,
    serial_port: Optional[str] = None,
    baud: int = DEFAULT_BAUD,
    full_flash: bool = False,
    pio_core_dir: Optional[Path] = None,
) -> list[str]:
    cmd = list(esptool_cmd) + ["--chip", "esp32c6"]
    if serial_port:
        cmd += ["--port", serial_port]
    cmd += ["--baud", str(baud), "write_flash"]

    if full_flash:
        missing: list[str] = []
        bootloader = firmware_path.parent / "bootloader.bin"
        partitions = firmware_path.parent / "partitions.bin"
        if not bootloader.is_file():
            missing.append("bootloader.bin")
        if not partitions.is_file():
            missing.append("partitions.bin")
        boot_app0 = discover_boot_app0(pio_core_dir=pio_core_dir)
        if boot_app0 is None:
            missing.append("boot_app0.bin")
        if missing:
            raise UploadError(
                "Missing companion image(s) required for --full-flash: " + ", ".join(missing)
            )
        cmd += [
            "0x0000",
            str(bootloader),
            "0x8000",
            str(partitions),
            "0xe000",
            str(boot_app0),
            "0x10000",
            str(firmware_path),
        ]
    else:
        cmd += ["0x10000", str(firmware_path)]

    return cmd


def main(argv: Optional[Sequence[str]] = None) -> int:
    args = parse_args(argv)
    try:
        firmware_path = resolve_firmware_path(args.firmware, env=args.env)
        validate_firmware_file(firmware_path)

        if args.port is not None and not (1 <= args.port <= 65535):
            raise UploadError(f"Invalid OTA port: {args.port} (must be 1..65535)")

        if args.method == "ota":
            espota_path = discover_espota(explicit_path=args.espota)
            ble_status: Optional[OtaStatus] = None
            if not args.dry_run and not args.skip_ble:
                ble_status = asyncio.run(
                    trigger_ble_ota(
                        ble_name=args.ble_name,
                        ble_address=args.ble_address,
                        ble_timeout=args.ble_timeout,
                    )
                )
            host, port = resolve_ota_target(args.host, args.port, ble_status=ble_status)
            cmd = build_ota_command(espota_path, host, port, firmware_path)
            target_summary = f"OTA {host}:{port}"
        else:
            esptool_cmd = discover_esptool(explicit_path=args.esptool)
            cmd = build_usb_command(
                esptool_cmd,
                firmware_path,
                serial_port=args.serial_port,
                baud=args.baud,
                full_flash=args.full_flash,
            )
            port_desc = args.serial_port if args.serial_port else "auto-detect"
            target_summary = f"USB serial ({port_desc}, {args.baud} baud, full_flash={args.full_flash})"

        print(f"Firmware: {firmware_path}")
        print(f"Target:   {target_summary}")
        if args.dry_run:
            if args.method == "ota" and not args.skip_ble:
                print("Note:     --dry-run skips BLE discovery/triggering.")
            print(f"Command:  {shlex.join(cmd)}")
            return 0

        print(f"Running:  {shlex.join(cmd)}")
        completed = subprocess.run(cmd, check=False)
        return completed.returncode
    except UploadError as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
