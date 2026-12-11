import asyncio
import contextlib
import io
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

REPO_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO_ROOT / "scripts"))

import upload_firmware as uf  # noqa: E402


class FakeBleDevice:
    def __init__(self, name: str = "ECHEX-5s-109843", address: str = "AA:BB:CC:DD:EE:FF") -> None:
        self.name = name
        self.address = address


class FakeBleakClient:
    def __init__(self, initial_status: bytes, transition_status: bytes | None = None, fail_write: bool = False) -> None:
        self.initial_status = initial_status
        self.transition_status = transition_status
        self.fail_write = fail_write
        self.notify_cb = None
        self.writes: list[tuple[str, bytes, bool]] = []
        self.entered = False
        self.exited = False
        self.stopped_notify = False
        self.current_status = initial_status

    async def __aenter__(self) -> "FakeBleakClient":
        self.entered = True
        return self

    async def __aexit__(self, exc_type, exc, tb) -> None:
        self.exited = True

    async def start_notify(self, uuid: str, callback) -> None:
        self.notify_cb = callback

    async def stop_notify(self, uuid: str) -> None:
        self.stopped_notify = True

    async def read_gatt_char(self, uuid: str) -> bytearray:
        return bytearray(self.current_status)

    async def write_gatt_char(self, uuid: str, data: bytes, response: bool = True) -> None:
        if self.fail_write and response:
            raise RuntimeError("write with response unsupported")
        self.writes.append((uuid, bytes(data), response))
        if self.transition_status is not None:
            self.current_status = self.transition_status
            if self.notify_cb is not None:
                self.notify_cb(uuid, bytearray(self.transition_status))


class UploadFirmwareTests(unittest.TestCase):
    def test_cli_help_exits_zero(self) -> None:
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            with self.assertRaises(SystemExit) as ctx:
                uf.parse_args(["--help"])
        self.assertEqual(ctx.exception.code, 0)
        help_text = buf.getvalue()
        for flag in (
            "--env",
            "--method",
            "--host",
            "--port",
            "--skip-ble",
            "--ble-name",
            "--ble-address",
            "--ble-timeout",
            "--serial-port",
            "--baud",
            "--full-flash",
            "--espota",
            "--esptool",
            "--dry-run",
        ):
            self.assertIn(flag, help_text)

    def test_resolve_and_validate_firmware_path(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            default_path = uf.resolve_firmware_path(None, env="esp32-c6-devkitc-1", repo_root=root)
            self.assertEqual(
                default_path,
                (root / ".pio" / "build" / "esp32-c6-devkitc-1" / "firmware.bin").resolve(),
            )

            custom_file = root / "release.bin"
            custom_file.write_bytes(b"\xe9\x00\x01")
            resolved = uf.resolve_firmware_path(str(custom_file), repo_root=root)
            self.assertEqual(resolved, custom_file.resolve())
            uf.validate_firmware_file(resolved)

            missing = root / "missing.bin"
            with self.assertRaises(uf.UploadError):
                uf.validate_firmware_file(missing)

            with self.assertRaises(uf.UploadError):
                uf.validate_firmware_file(root)

            empty = root / "empty.bin"
            empty.write_bytes(b"")
            with self.assertRaises(uf.UploadError):
                uf.validate_firmware_file(empty)

    def test_tool_discovery_overrides_path_and_platformio(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            pio_core = root / "pio"
            espota = pio_core / "packages" / "framework-arduinoespressif32" / "tools" / "espota.py"
            espota.parent.mkdir(parents=True)
            espota.write_text("# espota")

            esptool = pio_core / "packages" / "tool-esptoolpy" / "esptool.py"
            esptool.parent.mkdir(parents=True)
            esptool.write_text("# esptool")

            boot_app0 = (
                pio_core
                / "packages"
                / "framework-arduinoespressif32"
                / "tools"
                / "partitions"
                / "boot_app0.bin"
            )
            boot_app0.parent.mkdir(parents=True)
            boot_app0.write_bytes(b"\xff" * 8)

            self.assertEqual(
                uf.discover_espota(pio_core_dir=pio_core, which_fn=lambda _: None),
                espota.resolve(),
            )
            self.assertEqual(
                uf.discover_espota(explicit_path=str(espota), pio_core_dir=root / "none"),
                espota.resolve(),
            )
            self.assertEqual(
                uf.discover_esptool(
                    pio_core_dir=pio_core,
                    which_fn=lambda _: None,
                    find_spec_fn=lambda _: None,
                    python_executable="/usr/bin/python3",
                ),
                ["/usr/bin/python3", str(esptool.resolve())],
            )
            pio_core_bin = root / "pio_bin"
            esptool_bin = pio_core_bin / "packages" / "tool-esptool" / "esptool"
            esptool_bin.parent.mkdir(parents=True)
            esptool_bin.write_bytes(b"ELF")
            self.assertEqual(
                uf.discover_esptool(
                    pio_core_dir=pio_core_bin,
                    which_fn=lambda _: None,
                    find_spec_fn=lambda _: None,
                    python_executable="/usr/bin/python3",
                ),
                [str(esptool_bin.resolve())],
            )
            self.assertEqual(
                uf.discover_esptool(
                    pio_core_dir=root / "none",
                    which_fn=lambda _: None,
                    find_spec_fn=lambda name: object() if name == "esptool" else None,
                    python_executable="/usr/bin/python3",
                ),
                ["/usr/bin/python3", "-m", "esptool"],
            )
            self.assertEqual(uf.discover_boot_app0(pio_core_dir=pio_core), boot_app0.resolve())

            with self.assertRaises(uf.UploadError):
                uf.discover_espota(pio_core_dir=root / "empty", which_fn=lambda _: None)
            with self.assertRaises(uf.UploadError):
                uf.discover_esptool(
                    pio_core_dir=root / "empty",
                    which_fn=lambda _: None,
                    find_spec_fn=lambda _: None,
                )

    def test_parse_ota_status_and_resolve_target(self) -> None:
        ready = uf.parse_ota_status("READY 192.168.1.50 exercise-bike.local:3232")
        self.assertEqual(ready.state, "READY")
        self.assertEqual(ready.ip, "192.168.1.50")
        self.assertEqual(ready.hostname, "exercise-bike.local")
        self.assertEqual(ready.port, 3232)

        self.assertEqual(uf.parse_ota_status("IDLE").state, "IDLE")
        self.assertEqual(uf.parse_ota_status("CONNECTING").state, "CONNECTING")
        self.assertEqual(uf.parse_ota_status("UPDATING 42%").state, "UPDATING")

        err1 = uf.parse_ota_status("ERROR wifi timeout")
        self.assertEqual(err1.state, "ERROR")
        self.assertEqual(err1.error, "wifi timeout")

        err2 = uf.parse_ota_status("IDLE (err: auth failed)")
        self.assertEqual(err2.state, "ERROR")
        self.assertEqual(err2.error, "auth failed")

        self.assertEqual(uf.resolve_ota_target(None, None, ready), ("192.168.1.50", 3232))
        self.assertEqual(uf.resolve_ota_target("10.0.0.5", 4000, ready), ("10.0.0.5", 4000))
        self.assertEqual(uf.resolve_ota_target(None, None, None), ("exercise-bike.local", 3232))

        with self.assertRaises(uf.UploadError):
            uf.resolve_ota_target(None, 70000, None)

    def test_trigger_ble_ota_mocked_and_missing_bleak(self) -> None:
        # Missing bleak yields actionable error with install + --skip-ble hints
        with mock.patch.dict(sys.modules, {"bleak": None}):
            with self.assertRaises(uf.UploadError) as ctx:
                asyncio.run(uf.trigger_ble_ota())
            msg = str(ctx.exception)
            self.assertIn("requirements-upload.txt", msg)
            self.assertIn("--skip-ble", msg)

        # Transition IDLE -> READY
        client_idle = FakeBleakClient(
            initial_status=b"IDLE",
            transition_status=b"READY 192.168.1.77 exercise-bike.local:3232",
        )
        fake_bleak = mock.MagicMock()
        fake_bleak.BleakScanner.find_device_by_name = mock.AsyncMock(return_value=FakeBleDevice())
        fake_bleak.BleakClient.return_value = client_idle

        with mock.patch.dict(sys.modules, {"bleak": fake_bleak}):
            status = asyncio.run(uf.trigger_ble_ota(ble_timeout=2.0))
        self.assertEqual(status.state, "READY")
        self.assertEqual(status.ip, "192.168.1.77")
        self.assertEqual(len(client_idle.writes), 1)
        self.assertEqual(client_idle.writes[0][1], b"\x01")
        self.assertTrue(client_idle.stopped_notify)
        self.assertTrue(client_idle.exited)

        # Already READY skips sending 0x01
        client_ready = FakeBleakClient(initial_status=b"READY 192.168.1.88 exercise-bike.local:3232")
        fake_bleak.BleakScanner.find_device_by_address = mock.AsyncMock(return_value=FakeBleDevice())
        fake_bleak.BleakClient.return_value = client_ready
        with mock.patch.dict(sys.modules, {"bleak": fake_bleak}):
            status2 = asyncio.run(uf.trigger_ble_ota(ble_address="AA:BB:CC:DD:EE:FF", ble_timeout=2.0))
        self.assertEqual(status2.ip, "192.168.1.88")
        self.assertEqual(len(client_ready.writes), 0)

        # ERROR status fails cleanly and disconnects
        client_err = FakeBleakClient(initial_status=b"IDLE", transition_status=b"ERROR wifi_failed")
        fake_bleak.BleakClient.return_value = client_err
        with mock.patch.dict(sys.modules, {"bleak": fake_bleak}):
            with self.assertRaises(uf.UploadError):
                asyncio.run(uf.trigger_ble_ota(ble_timeout=2.0))
        self.assertTrue(client_err.exited)

    def test_build_ota_and_usb_commands_and_dry_run(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            fw = root / "firmware.bin"
            fw.write_bytes(b"\xe9\x01\x02\x03")
            espota = root / "espota.py"
            espota.write_text("#!/usr/bin/env python3\n")
            esptool = root / "esptool.py"
            esptool.write_text("#!/usr/bin/env python3\n")

            ota_cmd = uf.build_ota_command(
                espota, "192.168.1.50", 3232, fw, python_executable="/usr/bin/python3"
            )
            self.assertEqual(
                ota_cmd,
                ["/usr/bin/python3", str(espota), "-i", "192.168.1.50", "-p", "3232", "-f", str(fw)],
            )

            usb_cmd = uf.build_usb_command(
                ["/usr/bin/python3", str(esptool)], fw, serial_port="/dev/ttyACM0", baud=460800
            )
            self.assertEqual(
                usb_cmd,
                [
                    "/usr/bin/python3",
                    str(esptool),
                    "--chip",
                    "esp32c6",
                    "--port",
                    "/dev/ttyACM0",
                    "--baud",
                    "460800",
                    "write_flash",
                    "0x10000",
                    str(fw),
                ],
            )

            # Missing companion images for --full-flash raises error naming them
            with self.assertRaises(uf.UploadError) as ctx:
                uf.build_usb_command(
                    ["esptool"], fw, full_flash=True, pio_core_dir=root / "no_pio"
                )
            self.assertIn("bootloader.bin", str(ctx.exception))
            self.assertIn("partitions.bin", str(ctx.exception))
            self.assertIn("boot_app0.bin", str(ctx.exception))

            # Full flash with all companion images present
            (root / "bootloader.bin").write_bytes(b"\x01")
            (root / "partitions.bin").write_bytes(b"\x02")
            pio_core = root / "pio"
            boot_app0 = (
                pio_core
                / "packages"
                / "framework-arduinoespressif32"
                / "tools"
                / "partitions"
                / "boot_app0.bin"
            )
            boot_app0.parent.mkdir(parents=True)
            boot_app0.write_bytes(b"\x03")

            full_cmd = uf.build_usb_command(
                ["esptool"], fw, full_flash=True, pio_core_dir=pio_core
            )
            self.assertEqual(
                full_cmd[-8:],
                [
                    "0x0000",
                    str(root / "bootloader.bin"),
                    "0x8000",
                    str(root / "partitions.bin"),
                    "0xe000",
                    str(boot_app0.resolve()),
                    "0x10000",
                    str(fw),
                ],
            )

            # --dry-run in OTA and USB modes exits 0 without subprocess execution
            out_buf = io.StringIO()
            with contextlib.redirect_stdout(out_buf), mock.patch("subprocess.run") as run_mock:
                rc_ota = uf.main(
                    [str(fw), "--method", "ota", "--skip-ble", "--espota", str(espota), "--dry-run"]
                )
                rc_usb = uf.main(
                    [str(fw), "--method", "usb", "--esptool", str(esptool), "--dry-run"]
                )
            self.assertEqual(rc_ota, 0)
            self.assertEqual(rc_usb, 0)
            run_mock.assert_not_called()
            self.assertIn("exercise-bike.local:3232", out_buf.getvalue())
            self.assertIn("0x10000", out_buf.getvalue())

            # Missing firmware returns non-zero exit code 1
            err_buf = io.StringIO()
            with contextlib.redirect_stderr(err_buf):
                rc_missing = uf.main([str(root / "does_not_exist.bin"), "--dry-run"])
            self.assertEqual(rc_missing, 1)


if __name__ == "__main__":
    unittest.main()
