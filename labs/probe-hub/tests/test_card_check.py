"""Exercise the local card transfer protocol without touching a device."""

import io
from contextlib import nullcontext, redirect_stdout
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
from unittest import TestCase
from unittest.mock import Mock, patch

from link import Error
import target

experiments = Path(__file__).resolve().parents[1] / "experiments"
with (
    patch.object(sys, "path", [str(experiments), *sys.path]),
    patch.object(target, "ocd_args", target.ocd_args),
):
    from card_check import bench_card


class CardRead(TestCase):
    def transfer(self, *lines):
        serial = Mock()
        serial.read_until.side_effect = lines
        with (
            patch.object(bench_card, "identity"),
            patch.object(bench_card, "who"),
            patch.object(bench_card, "bridge", return_value=nullcontext(serial)),
            patch.object(bench_card, "PRIVATE", self.directory),
            redirect_stdout(io.StringIO()),
        ):
            bench_card.command(None, None, "read 3 /demo name")
        serial.write.assert_called_once_with(b"read 3 /demo name\n")

    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)

    def test_short_prefix(self):
        self.transfer(b"DATA 616263\n", b"FILE size=900 read=3 crc=352441c2\n", b"OK\n")
        self.assertEqual((self.directory / "reply").read_bytes(), b"abc")

    def test_integrity(self):
        for footer in (
            b"FILE size=2 read=3 crc=352441c2\n",
            b"FILE size=900 read=2 crc=352441c2\n",
            b"FILE size=900 read=3 crc=00000000\n",
            b"ERR card status\n",
            b"OK\n",
        ):
            with self.subTest(footer=footer), self.assertRaises(Error):
                self.transfer(b"DATA 616263\n", footer, b"OK\n")
            self.assertFalse((self.directory / "reply").exists())
