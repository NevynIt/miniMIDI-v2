"""Synthetic tests only. No hardware access, private keys or real recordings."""

from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zlib

import numpy as np
from analyze import measure, report
from capture import collect, fetch, mute, windows
from link import Error
from phase import compare, warning
from summary import rows, silence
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

    def test_shift_control(self):
        y = 8388608 * 0.001 * np.sin(2 * np.pi * np.arange(7680) / 40)
        r = measure(y, 1200)
        self.assertAlmostEqual(r["h"][0], -60, places=2)
        self.assertLess(max(r["fixed"]), -140)
        with self.assertRaises(ValueError):
            measure(y, 980)

    def test_silence_meter(self):
        stats = {"bins": "2,3840,1920/" * 21, "floor": "2,11520", "signal": "2,30720"}
        self.assertLess(windows(stats)[0][2], -200)
        with self.assertRaises(Error):
            windows(dict(stats, signal="2,0"))

    def test_previous_latch(self):
        with patch.object(rig, "PRIOR_STOP", __file__), patch.object(
            rig.time, "time", return_value=rig.END - 100
        ):
            self.assertTrue(rig.closed())

    def test_quiet_evidence(self):
        log = (
            Path(__file__).resolve().parents[2] / "docs/results/r30/measurements.log"
        ).read_text()
        meters = list(silence(log))
        self.assertEqual(len(meters), 16)
        self.assertTrue(all(m["dc_percent_20_40"] > 98 for m in meters))
        self.assertTrue(all(m["peak_120_180"] < -55 for m in meters))
        responses = list(rows(log))
        self.assertEqual(len(responses), 44)
        for src in "AC":
            seen = [r for r in responses if r["source"] == src]
            self.assertEqual(
                [(r["drive_peak"], r["hz"], r["mic"]) for r in seen],
                [
                    (db, hz, mic)
                    for db in range(-72, -51, 4)
                    for hz in (1000, 1200)
                    if db < -52 or hz == 1000
                    for mic in "AB"
                ],
            )
            for r in seen:
                if r["drive_peak"] in (-60, -56):
                    self.assertGreaterEqual(float(r["margin1"]), 15)
            warnings = [
                (r["drive_peak"], r["mic"])
                for r in seen
                if float(r["margin1"]) >= 15
                and float(r["apparent"]) > -30
                and max(float(r[f"margin{k}"]) for k in range(2, 6)) >= 12
            ]
            self.assertEqual(warnings, [(-52, "A" if src == "A" else "B")])
        with self.assertRaises(ValueError):
            list(rows(log.replace("hz=1200", "hz=1000", 1)))
        with self.assertRaises(ValueError):
            list(silence(log.replace("bins=", "bins=0,0,0/", 1)))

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
