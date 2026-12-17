"""Measure the Duet return with a left-only chirp and collect the real stereo response."""

import math
import subprocess as sp
import time
import wave
from array import array

from console import Console
from run import ROOT, cpu

with Console() as c:
    s = c.send("status")
    assert "fx" in s and not s["streams"] and not s["engine"][0]
    opts = [
        "-q",
        "-D",
        c.board["pcm"],
        "-c2",
        "-r48000",
        "-fS16_LE",
        "-traw",
        "--period-size=48",
        "--buffer-size=1536",
    ]
    chirp = array("h")
    for t in range(2400):
        chirp.extend((int(17000 * math.exp(-t / 700) * math.sin(0.14 * t - 0.00002 * t * t)), 0))
    stim = bytes(38400) + chirp.tobytes() + bytes(192000 * 6)
    path = ROOT / "build/chirp.raw"
    path.write_bytes(stim)
    try:
        with wave.open(str(ROOT / "build/duet-fx.wav"), "wb") as out:
            out.setparams((2, 2, 48000, 0, "NONE", ""))
            for mode in range(4):
                c.send(f"fx {mode} 100")
                time.sleep(0.04)
                with (
                    sp.Popen(["arecord", *opts, "-d2"], stdout=sp.PIPE) as rec,
                    sp.Popen(["aplay", *opts, path]) as play,
                ):
                    c.send("clear")
                    data = rec.communicate(timeout=4)[0]
                    s = c.send("status")
                    play.terminate()

                a = array("h", data)
                start = next(i for i, v in enumerate(a[::2]) if abs(v)>100)
                right = a[2 * start + 1 :: 2]
                hit = next((i for i, v in enumerate(right) if abs(v) > 5), None)
                print(
                    mode,
                    hit,
                    max(map(abs, right)),
                    cpu(s, 1),
                    s["miss"],
                    s["under"],
                    s["over"],
                    flush=True,
                )
                assert s["fx"][:2] == [mode, 100] and not any(
                    s[k] for k in ("miss", "over", "under", "bad")
                )
                if mode == 0:
                    assert hit is None and chirp.tobytes() in data
                if mode == 1:
                    assert 7680 <= hit < 7700 and max(right[15360:17760]) > 300
                if mode == 2:
                    assert 1348 <= hit < 1370 and max(right[12000:18000]) > 30
                if mode == 3:
                    assert hit < 8 and max(right) > 3000
                out.writeframes(data[(start - 2400) * 4 : (start + 57600) * 4])
    finally:
        c.send("quiet")
