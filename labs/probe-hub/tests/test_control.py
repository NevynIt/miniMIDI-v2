"""Run the CLI over a real raw tty against the native control engine."""

from contextlib import redirect_stdout
from io import StringIO
import os
from pathlib import Path
import pty
import runpy
import subprocess
import sys
import tty
import unittest
from unittest.mock import patch

from link import Control, Error, USB, lock


@unittest.skipUnless(
    Path("build/console").exists(), "Run tests/offline.sh to build console"
)
class Console(unittest.TestCase):
    def setUp(self):
        master, slave = pty.openpty()
        tty.setraw(slave)
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        proc = subprocess.Popen(["build/console"], stdin=master, stdout=master)
        self.addCleanup(proc.wait, 3)
        self.addCleanup(proc.terminate)
        self.d = USB(
            "virtual",
            "0",
            "0",
            "1111222233334444",
            "hub",
            (os.ttyname(slave), "a", "b", "c"),
        )
        discover = patch("link.discover", return_value=[self.d])
        discover.start()
        self.addCleanup(discover.stop)

    def cli(self, line):
        output = StringIO()
        with patch.object(sys, "argv", ["probe", *line.split()]), redirect_stdout(
            output
        ):
            runpy.run_path("host/probe")["main"]()
        return output.getvalue().strip()

    def test_roundtrip(self):
        self.assertIn(self.d.serial, self.cli("info"))
        self.assertIn("tx=12 rx=13", self.cli("pins 2"))
        self.assertIn("enabled=1", self.cli("uart 2 on"))
        self.assertIn("slot=1", self.cli("select 1"))
        with self.assertRaisesRegex(Error, "BUSY"):
            self.cli("reset 2")
        self.assertIn("via=SWD", self.cli("reset 1"))
        self.assertIn("slot=0", self.cli("release force"))
        self.assertIn("enabled=1", self.cli("diagnostics 2"))
        with self.assertRaisesRegex(Error, "NO_TARGET"):
            self.cli("reset 3")
        self.assertIn("faults=1", self.cli("diagnostics"))
        self.assertIn("OK SELFTEST", self.cli("selftest"))

    def test_read_only_during_session(self):
        self.cli("select 1")
        with lock(self.d.serial):
            self.assertIn("slot=1", self.cli("status"))
            for command in (
                "select 2",
                "deselect",
                "release force",
                "reset 1",
                "reboot",
                "bootsel",
            ):
                with self.assertRaisesRegex(Error, "BUSY"):
                    self.cli(command)
        self.assertIn("slot=1", self.cli("status"))

    def test_serial_mismatch_and_overlong_line(self):
        with Control(self.d, 1) as c:
            with self.assertRaisesRegex(Error, "ERR LINE"):
                c.ask("x" * 100 + "SELECT 2")
            self.assertIn("slot=0", c.ask("STATUS"))
        other = self.d._replace(serial="1234567890ABCDEF")
        with patch("link.discover", return_value=[other]), self.assertRaisesRegex(
            Error, "identity mismatch"
        ), Control(other, 1):
            self.fail("Opened the wrong controller")
