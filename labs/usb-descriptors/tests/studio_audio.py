"""Inject real USB playback into X and Y. Capture the isolated wet bus via ALSA."""

import json
import math
import struct
import subprocess as sp
import sys
import time
from array import array
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from perform import Studio

root = Path("build")
with Studio() as c:
    c.ready()
    opts = [
        "-q",
        "-D",
        c.board["pcm"],
        "-fS16_LE",
        "-r48000",
        "-c2",
        "--period-size=48",
        "--buffer-size=1536",
        "-traw",
    ]
    tone = array("h")
    for i in range(48000):
        tone.extend(
            (round(7000 * math.sin(2 * math.pi * i * 440 / 48000)) if 4800 <= i < 6720 else 0, 0)
        )
    raw = root / "pulse.raw"
    raw.write_bytes(tone.tobytes())

    def test(name, x, y):
        for line in [
            "halt",
            "audio 0 4",
            "audio 1 0",
            "audio 5 " + ("8" if y else "1"),
            "audio 6 1",
            f"bus 0 {x} 94",
            f"bus 1 {y} 97",
            "master 100",
            "clear",
        ]:
            c.ask(line)
        wet = root / f"{name}.raw"
        with sp.Popen(["arecord", *opts, "-d2", wet]) as rec:
            time.sleep(0.28)
            with sp.Popen(["aplay", *opts, raw]) as player:
                time.sleep(0.84)
                s = c.ask("status")
                player.wait(timeout=3)
            rec.wait(timeout=4)
        pcm = array("h", wet.read_bytes())
        a = pcm[::2]
        first = next((i for i, v in enumerate(a) if abs(v) > 140), -1)
        peak = max(map(abs, a))
        tail = max(map(abs, a[first + 6500 : first + 16000]), default=0)
        print(name, first, peak, tail, s["engine"], s["under"], s["over"], s["miss"], flush=True)
        assert (
            first >= 0
            and 300 < peak < 32767
            and max(map(abs, pcm[1::2])) == 0
            and s["engine"][3] == 0
        )
        if name == "custom":

            def energy(hz):
                import cmath

                return abs(
                    sum(
                        v * cmath.exp(2j * math.pi * i * hz / 48000)
                        for i, v in enumerate(a[first + 200 : first + 1800])
                    )
                )

            print("Folded 880 Hz / fundamental 440 Hz", round(energy(880) / energy(440), 2))
            assert energy(880) > 5 * energy(440)
        return first, tail

    try:
        c.ask("show 0")
        c.ask("halt")
        direct, _ = test("drive", 3, 0)
        echo, repeat = test("echo", 1, 0)
        assert abs(echo - direct - 7680) < 1600 and repeat > 1000
        room, tail = test("reverb", 2, 0)
        assert room > direct and tail > 100
        chained, tail = test("chain", 1, 2)
        assert chained > echo and tail > 50
        # From the actual saved browser project, including the VM effect image.
        data = bytes.fromhex(json.loads((root / "session.mms").read_text())["bytes"])
        size = struct.unpack_from("<I", data, 36)[0]
        offset = 456 + sum(struct.unpack_from("<3I", data, 24))
        c.install(4, data[offset : offset + size])
        vm, _ = test("custom", 4, 0)
        assert abs(vm - direct) < 1600
    finally:
        c.ask("quiet")
