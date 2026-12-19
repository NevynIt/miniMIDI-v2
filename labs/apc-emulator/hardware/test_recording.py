"""Synthetic recorder checks. No discovery, device handles or recordings."""

from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import wave

import mido
import take
from export import export
from link import Error


class Recorder(unittest.TestCase):
    def test_tail(self):
        # The mix consumed the first event. A panel event is still in the host
        # queue and a key release in the device queue when audio ends.
        stream = ["R20 C test tx=55 fail=0 rx=3 over=0 err=0 in=1", "1450000 0 803c00"]
        with (
            patch.object(take, "request", side_effect=stream) as request,
            patch.object(take, "log"),
        ):
            tail = take.drain(None, [[1400000, 1, 176, 55, 125]], 1)
        self.assertEqual([x.args[1] for x in request.call_args_list], ["who", "read"])
        self.assertEqual(tail, [[1400000, 1, 176, 55, 125], [1450000, 0, 128, 60, 0]])
        with tempfile.TemporaryDirectory() as name, redirect_stdout(io.StringIO()):
            home = Path(name)
            events = [
                {"time": 1100000, "received": [[1100000, 0, 144, 60, 93]]},
                {"startUs": 1000000, "time": 1500000, "tail": tail},
            ]
            (home / "timeline.jsonl").write_text(
                "".join(json.dumps(r) + "\n" for r in events)
            )
            for mic in (1, 2):
                (home / f"mic{mic}.raw").write_bytes(bytes(4000))
            (home / "mix.raw").write_bytes(bytes(48000 * 4 // 2))
            export(home)
            trace = json.loads((home / "input.json").read_text())
            self.assertEqual(
                trace["events"],
                [
                    [100000, 0, 144, 60, 93],
                    [400000, 1, 176, 55, 125],
                    [450000, 0, 128, 60, 0],
                ],
            )
            midi = mido.MidiFile(home / "input.mid")
            self.assertAlmostEqual(midi.length, 0.5)
            self.assertEqual([t[1].port for t in midi.tracks[1:]], [0, 1])
            self.assertEqual(
                [event.bytes() for event in midi if not event.is_meta],
                [e[2:] for e in trace["events"]],
            )
            for file, rate in [("direct.wav", 48000), ("room.wav", 8000)]:
                with wave.open(str(home / file)) as wav:
                    self.assertEqual(
                        (wav.getframerate(), wav.getnframes(), wav.getnchannels()),
                        (rate, rate // 2, 2),
                    )

    def test_usb_loss(self):
        for status in ("rx=4 over=1", "rx=2 over=0"):
            with (
                patch.object(
                    take,
                    "request",
                    return_value=f"R20 C test fail=0 {status} err=0 in=1",
                ),
                patch.object(take, "log"),
            ):
                with self.assertRaises(Error):
                    take.drain(None, [], 3)


if __name__ == "__main__":
    unittest.main()
