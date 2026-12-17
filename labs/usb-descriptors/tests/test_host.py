import json
import math
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "host"))
import capture
import report
import run
import server
import studio


class TestHost(unittest.TestCase):
    def test_tone(self):
        for f in [20, 220, 440, 523, 20000]:
            samples = [round(4096 * math.sin(2 * math.pi * i * f / 48000)) for i in range(48000)]
            measured = capture.analyze(samples)
            self.assertAlmostEqual(measured["hz"], f, delta=0.45)
            self.assertEqual(len(measured["wave"]), 600)
        self.assertEqual(capture.analyze([0] * 480)["hz"], 0)
        with self.assertRaises(ValueError):
            capture.analyze([])

    def test_profile(self):
        p = json.loads(subprocess.check_output([ROOT / "build/profile"]))
        self.assertEqual(p["strings"][9:13], ["mM_MIDI 1", "mM_MIDI 2", "mM_LEDS", "mM_SYNTH"])
        with tempfile.TemporaryDirectory() as d:
            raw = Path(d) / "descriptors"
            data = bytearray(p["device"] + p["config"])
            raw.write_bytes(data)

            def compare():
                return subprocess.run(
                    [ROOT / "build/profile", "--compare", raw], check=False, capture_output=True
                )

            self.assertEqual(compare().returncode, 0)
            data[-12] = 7
            raw.write_bytes(data)
            self.assertIn(b"MSC OUT", compare().stderr)
            raw.write_bytes(b"")
            self.assertNotEqual(compare().returncode, 0)
        self.assertNotEqual(
            subprocess.run(
                [ROOT / "build/profile", "4x"], check=False, capture_output=True
            ).returncode,
            0,
        )

    def test_commands(self):
        for s in [
            "load 0 0 0",
            "quiet\nloop 0",
            "flash",
            "reset",
            "/dev/sda",
            "loop 3",
            "tone 7 100",
            "depth -1",
            "patch 8 1",
            "patch 1 7",
            "engine 2",
        ]:
            self.assertFalse(server.COMMAND.fullmatch(s), s)
        for s in [
            "loop 0",
            "tone 1 8000",
            "quiet",
            "echo 1",
            "clear",
            "depth 3",
            "patch 7 4",
            "patch 1 6",
            "engine 1",
        ]:
            self.assertTrue(server.COMMAND.fullmatch(s), s)
        for value in [False, -1, 15, "3", None]:
            with self.assertRaises(ValueError):
                server.action({"action": "run", "depth": value})
        with patch.object(server, "Console") as console:
            with self.assertRaises(ValueError):
                server.action({"action": "command", "command": "load 999 0 0"})
            console.return_value.__enter__.return_value.send.assert_not_called()

    def test_instrument(self):
        mono = studio.voice()
        lanes = studio.samples(studio.route(mono))
        self.assertEqual(lanes[2::4], mono)
        for i in [0, 1, 3]:
            self.assertFalse(any(lanes[i::4]))
        board = {"pcm": "hw:2,0"}
        with patch.object(studio.subprocess, "run") as send:
            for bad in [None, [], [True], [-1], [128], [60] * 7, [1.01]]:
                with self.assertRaises(ValueError):
                    studio.midi(board, 1, bad, True)
            send.assert_not_called()
            studio.midi(board, 4, [60, 64], False, channel=16)
            self.assertEqual(send.call_args.args[0][2:], ["hw:2,0,3", "-S", "8f 3c 00 8f 40 00"])

    def test_meter(self):
        self.assertEqual(run.cpu({"core0": [7, 40, 0, 0]}, 0), 17.5)
        self.assertEqual(run.cpu({"core1": [0, 0, 0, 0]}, 1), 0)

    def test_trace(self):
        def point(second, late):
            return {
                "host": {"elapsed": second, "wrong": 0},
                "pico": {
                    "core0": [10 * second, 100 * second],
                    "core1": [70 * second, 100 * second],
                    "rx": 48000 * second,
                    "tx": 48000 * second,
                    "late": late,
                },
            }

        observations = [point(0, 0), point(1, 1), point(2, 1)]
        summary = report.summarize(observations)
        self.assertEqual([x["late"] for x in summary], [1, 0])
        self.assertEqual(summary[-1]["cpu"], [10, 70])
        with self.assertRaises(ValueError):
            report.summarize(observations[::2])
        with self.assertRaises(ValueError):
            report.summarize([dict(observations[0], pico=None)])
