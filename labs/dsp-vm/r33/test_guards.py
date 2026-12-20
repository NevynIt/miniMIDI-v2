"""Offline negative checks. Substitute fake USB, serial and flash at the boundary."""

import errno
import io
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import Mock, patch

import board as b
from board import identify


class Recovery(unittest.TestCase):
    def setUp(self):
        for name in (
            "node",
            "route",
            "identify",
            "pico",
            "connect",
            "guard",
            "read_flash",
        ):
            # Never open a device, even when testing a missing guard.
            p = patch.object(b, name)
            setattr(self, name, p.start())
            self.addCleanup(p.stop)
        t = tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.usb = Path(t.name) / "usb3" / "3-3"
        self.usb.mkdir(parents=True)
        for k, v in {"devnum": "26", "serial": b.UID, "product": b.CDC[-1]}.items():
            (self.usb / k).write_text(v)
        p = patch.object(b, "USB", self.usb)
        p.start()
        self.addCleanup(p.stop)

    def test_change_during_reenumeration(self):
        values = [OSError(errno.ENODEV, "detached"), "25", "26", "active", "100mA"]
        self.route.return_value = 26
        with (
            patch.object(b, "attr", side_effect=values),
            redirect_stdout(io.StringIO()),
        ):
            self.assertEqual(b.wait_usb(25, b.CDC, 1), 26)
        self.route.assert_called_once_with(b.CDC)

    def test_reject_other_chip(self):
        self.pico.return_value = "type: RP2350\npackage: QFN80\nchipid: 0x1234"
        with self.assertRaisesRegex(RuntimeError, "chipid"):
            identify()
        self.pico.assert_called_once_with("info", "-d")

    def test_unknown_flash_stays_in_rom(self):
        self.pico.return_value = "there is no partition table"
        self.read_flash.return_value = bytes(b.APP_BYTES)
        with self.assertRaisesRegex(RuntimeError, "unrecognized application"):
            b.resume()
        self.pico.assert_called_once_with("partition", "info")
        self.connect.assert_not_called()

    def test_reject_unknown_ram(self):
        (self.usb / "rescue.uf2").write_bytes(bytes(512))
        with (
            patch.object(b, "BUILD", self.usb),
            self.assertRaisesRegex(RuntimeError, "RAM UF2"),
        ):
            b.ram("rescue")
        self.pico.assert_not_called()

    def test_serial_command_and_confirmation(self):
        port = Mock()
        port.readline.return_value = b"R33 BOOTSEL\n"
        self.route.return_value = 25
        with patch.object(b, "wait_usb") as wait, redirect_stdout(io.StringIO()):
            b.to_rom(port)
        port.write.assert_called_once_with(b"BOOTSEL\n")
        port.close.assert_called_once()
        wait.assert_called_once_with(25, b.ROM)


if __name__ == "__main__":
    unittest.main()
