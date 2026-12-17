"""Profile compatibility and MIDI replay validation, independent of the bench."""

import json
import subprocess
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "host"))
from export import profile_args

import engine


class EngineTest(unittest.TestCase):
    def test_profile_import(self):
        for n in range(1, 7):
            profile = json.loads(
                subprocess.check_output([ROOT / "build/profile", "--midi", str(n)])
            )
            self.assertEqual(len(profile["strings"]), 10 + n)
            self.assertIn(f"#define MM_MIDI_PORTS {n}\n", profile["header"])
            self.assertEqual(
                profile,
                json.loads(
                    subprocess.check_output([ROOT / "build/profile", *profile_args(profile)])
                ),
            )
            profile["midiPorts"] = n + 1
            with self.assertRaises(ValueError):
                profile_args(profile)
        legacy = json.loads((ROOT / "artifacts/duo.json").read_text())
        self.assertEqual(profile_args(legacy)[1], "4")
        for value in (0, -1, 7, True, "4", 4.0):
            with self.assertRaises(ValueError):
                profile_args(dict(legacy, midiPorts=value))

    def test_schedule(self):
        for n in range(1, 7):
            seq = engine.schedule(engine.chord(n), n, 2)
            self.assertEqual({p for _, p, _ in seq}, set(range(1, n + 1)))
            self.assertEqual(len(seq), 24)
        event = {"ms": 100, "port": 1, "bytes": [192, 8]}
        self.assertEqual(engine.schedule([event], 1, 2), [(100, 1, bytes([192, 8]))])
        for bad in [
            {"ms": -1},
            {"ms": 2000},
            {"port": True},
            {"port": 2},
            {"bytes": [192, 0, 1]},
            {"bytes": [144, 128, 100]},
            {"bytes": [64, 0]},
            {"bytes": [240]},
        ]:
            with self.assertRaises(ValueError):
                engine.schedule([dict(event, **bad)], 1, 2)
        with self.assertRaises(ValueError):
            engine.schedule([event, dict(event, ms=0)], 1, 2)

    def test_pcm(self):
        data = engine.samples(engine.stimulus(ROOT / "artifacts/phrase.wav", 4, 3, 3, False))
        self.assertEqual(len(data), 48000 * 3 * 4)
        self.assertTrue(any(data[2::4]))
        for c in [0, 1, 3]:
            self.assertFalse(any(data[c::4]))
        self.assertFalse(any(engine.stimulus(None, 2, 1, 1, True)))
        with self.assertRaises(ValueError):
            engine.stimulus(None, 2, 3, 1, False)
