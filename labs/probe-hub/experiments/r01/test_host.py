"""Synthetic tests only. No hardware access, private keys or real recordings."""

from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zlib

import numpy as np
from analyze import measure, report
from capture import collect, fetch, mute
from link import Error
from phase import compare, warning
from summary import rows
import rig


class Fake:
    def __init__(self, pcm=b""):
        self.rx = b""
        self.writes = []
        self.pcm = pcm

    def write(self, cmd):
        self.writes.append(cmd)
        if cmd == b"get\n":
            self.rx = f"PCM {zlib.crc32(self.pcm):08x}\n".encode() + self.pcm

    def reset_input_buffer(self):
        self.rx = b""

    @property
    def in_waiting(self):
        return min(len(self.rx), 4096)

    def read(self, n):
        out, self.rx = self.rx[:n], self.rx[n:]
        return out


class Host(unittest.TestCase):
    def test_present_stop_prevents_arm(self):
        with tempfile.TemporaryDirectory() as work, patch.object(
            rig, "STOP", work + "/stop"
        ):
            Path(rig.STOP).touch()
            p = Fake()
            with self.assertRaises(Error):
                collect({1: p}, "zero", "zero")
            self.assertFalse(p.writes)

    def test_stop_at_run(self):
        with tempfile.TemporaryDirectory() as work, patch.object(
            rig, "STOP", work + "/stop"
        ), patch.object(rig.time, "time", return_value=rig.END - 3600):

            class Observer(Fake):
                def write(self, cmd):
                    super().write(cmd)
                    if cmd == b"zero\n":
                        self.rx = b"READY\n"
                    if cmd == b"G":
                        Path(rig.STOP).touch()

            ports = {i: Observer() for i in [1, 2, 3]}
            with self.assertRaises(Error):
                try:
                    collect(ports, "zero", "zero")
                finally:
                    mute(ports)
            self.assertTrue(all(p.writes[-1] == b"!" for p in ports.values()))

    def test_sunset(self):
        with patch.object(rig.time, "time", return_value=rig.END):
            self.assertTrue(rig.closed())

    def test_mute_no_link(self):
        class Lost(Fake):
            def write(self, cmd):
                raise OSError()

        ports = {1: Lost(), 2: Fake(), 3: Fake()}
        mute(ports)
        self.assertEqual(ports[3].writes, [b"!"])

    def test_checked_dual_capture(self):
        with patch.object(rig, "closed", return_value=False):
            pcm = bytes(range(256)) * 120
            parts = fetch({1: Fake(pcm), 2: Fake(pcm[::-1]), 3: Fake()})
            self.assertEqual(parts, {1: pcm, 2: pcm[::-1]})

            class Bad(Fake):
                def write(self, cmd):
                    super().write(cmd)
                    self.rx = self.rx[:-1] + bytes([self.rx[-1] ^ 1])

            with self.assertRaises(Error):
                fetch({1: Bad(pcm), 2: Fake(pcm)})

    def test_tone(self):
        x = np.arange(7680) * 2 * np.pi / 48
        y = np.rint(8388608 * (0.01 * np.sin(x) + 0.0001 * np.sin(2 * x))).astype("<i4")
        m = measure(y)
        self.assertAlmostEqual(m["h"][0], -40, places=2)
        self.assertAlmostEqual(m["apparent"], -40, places=2)
        self.assertEqual(measure(np.full(7680, -8388608))["clipped"], 7680)
        with self.assertRaises(ValueError):
            report(y.tobytes(), {"signal": "1,1"})

    def test_phase_across_levels(self):
        drive = np.arange(-72, -52, 4)
        t = 2 * np.pi * np.arange(7680) / 48000
        x = 10 ** (drive[:, None] / 20) * np.sin(1000 * t + 1.0)
        m = compare(drive, x)
        self.assertAlmostEqual(m["slope"], 1.0)
        self.assertAlmostEqual(m["r"], 1.0)
        self.assertAlmostEqual(m["spread"], 0.0)
        # A nearby drifting line can enter a 10 Hz bin without staying
        # phase-locked to the tone.
        peak, span, change = warning(x[-1] + 0.0002 * np.sin(1997 * t), 2)
        self.assertEqual(peak, 1997)
        self.assertLess(span[0], 0.1)
        self.assertAlmostEqual(span[1], 108.0, delta=0.1)
        self.assertLess(abs(change), 0.01)

    def test_numeric_evidence(self):
        log = (
            Path(__file__).resolve().parents[2] / "docs/results/r01/measurements.log"
        ).read_text()
        result = list(rows(log))
        self.assertEqual(len(result), 24)
        self.assertEqual(
            {(r["source"], r["mic"]) for r in result},
            {("A", "A"), ("A", "B"), ("C", "A"), ("C", "B")},
        )
        self.assertEqual(sum(r["count"] for r in result), 184320)
        self.assertEqual(max(int(r["gap_us"]) for r in result), 4)
        with self.assertRaises(ValueError):
            list(rows(log.replace("frames=20160", "frames=20159")))
        with self.assertRaises(ValueError):
            list(rows(log.replace("CRC OK", "BAD CRC")))


if __name__ == "__main__":
    unittest.main()
