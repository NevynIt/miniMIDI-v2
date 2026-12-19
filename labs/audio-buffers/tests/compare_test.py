import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
import compare


class TestCapture(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.raw = subprocess.check_output([compare.ROOT / "build/render", "2"])

    def measure(self, raw):
        with tempfile.TemporaryDirectory() as folder:
            return compare.measure(raw, self.raw, 2, Path(folder))

    def test_padding(self):
        r = self.measure(bytes(8 * 53) + self.raw + bytes(8 * 27))
        self.assertTrue(r["match"])
        self.assertEqual(r["usb_prefix_frames"], 53)
        self.assertEqual(r["note_to_dry_frames"], 96)
        self.assertEqual(r["note_to_echo_frames"], 192)
        self.assertEqual(r["repeat_frames"], 12000)

    def test_loss(self):
        x = self.raw
        r = self.measure(x[:800] + x[808:] + bytes(8))
        self.assertFalse(r["match"])
        # The next three status values are all zero. Offset 7 is the first observable change.
        self.assertEqual(r["marker_first_difference"], 103)
        with self.assertRaises(ValueError):
            self.measure(x[:-8])

    def test_release(self):
        x = bytearray(self.raw)
        stamp = lambda k, i, v: struct.pack_into("<h", x, (k * 32 + i) * 8 + 6, v)
        for k, t, n in [(743, 0, 0), (744, 741, 1)]:
            stamp(k, 2, t)
            stamp(k, 4, n)
        stamp(746, 5, 0)
        r = self.measure(x)
        self.assertEqual((r["b_late_releases"], r["c_missing_releases"]), (1, 1))
        self.assertFalse(r["match"])


if __name__ == "__main__":
    unittest.main()
