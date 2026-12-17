"""Record First Light from a real idle Ensemble device. No software synth."""

import json
import os
import select
import subprocess as sp
import time
import wave
from array import array
from pathlib import Path

from console import Console
from run import cpu

out = Path("build")
out.mkdir(exist_ok=True)
with Console() as c:
    s = c.send("status")
    assert (
        s.get("images") == [0, 0, 0]
        and not s["streams"]
        and not s["engine"][0]
        and not s["duet"][4]
    )

    def send(cmd):
        os.write(c.fd, ("@" + cmd + "\n").encode())
        raw = b""
        while select.select([c.fd], [], [], 1)[0]:
            chunk = os.read(c.fd, 4096)
            assert chunk
            raw += chunk
            if b"\x1e" in raw and raw.endswith(b"\n"):
                break
        text = raw.split(b"\x1e")[-1].strip()
        if text == b"OK":
            return
        if text.startswith(b"{"):
            return json.loads(text)
        raise RuntimeError((cmd, raw))

    opts = [
        "-q",
        "-D",
        c.board["pcm"],
        "-fS16_LE",
        "-r48000",
        "-c2",
        "--period-size=48",
        "--buffer-size=1536",
    ]
    raw = out / "first-light.raw"
    metrics = []
    try:
        for cmd in (
            "normal",
            "song 1",
            "audio 0 1",
            "audio 1 2",
            "audio 2 3",
            "audio 3 3",
            "audio 4 3",
            "audio 5 3",
            "program 1 0",
            "program 2 1",
            "cc 1 7 84",
            "cc 2 7 78",
            "fx 2 60 1",
        ):
            send(cmd)
        with (
            sp.Popen(["arecord", *opts, "-traw", "-d16", raw]) as rec,
            sp.Popen(["aplay", *opts, "-traw", "-d17", "/dev/zero"]) as play,
        ):
            time.sleep(0.45)
            send("clear")
            send("start")
            os.write(
                c.fd,
                b"eval for i=1,48 do mm.dsp.cc(1,74,22+math.abs(8-i%16)*10) mm.sleep(268) end print('First Light')\n",
            )
            start = time.monotonic()
            for i in range(60):
                time.sleep(max(0.001, start + 0.25 * (i + 1) - time.monotonic()))
                if i == 12:
                    send("scene 1")
                if i == 29:
                    send("scene 2")
                if i == 38:
                    send("scene 0")
                if i == 46:
                    send("fx 1 72 1")
                if i == 56:
                    send("halt")
                s = send("status")
                s["elapsed"] = round(time.monotonic() - start, 4)
                s["cpuPercent"] = [cpu(s, j) for j in range(2)]
                metrics.append(s)
                send("score grid 5 0")
                if i % 4 == 0 or i == 59:
                    print(
                        i,
                        s["seq"][3],
                        s["cpuPercent"],
                        *[
                            s[k]
                            for k in (
                                "maxBlockUs",
                                "miss",
                                "late",
                                "under",
                                "over",
                                "drops",
                                "gapUs",
                            )
                        ],
                        flush=True,
                    )
            rec.wait(timeout=4)
            play.terminate()
    finally:
        send("quiet")
    (out / "ensemble-results.json").write_text(json.dumps(metrics, indent=2) + "\n")
    pcm = array("h", raw.read_bytes())
    for channel in [0, 1]:
        a = pcm[channel::2]
        print("peak", max(map(abs, a)), "clipped", sum(x in (-32768, 32767) for x in a))
        assert max(a) > 500 and max(a) < 32767 and min(a) > -32768
    with wave.open(str(out / "first-light.wav"), "wb") as f:
        f.setparams((2, 2, 48000, 0, "NONE", "NONE"))
        f.writeframes(pcm.tobytes())
    assert {m["seq"][7] for m in metrics} == {0, 1, 2}
    assert max(m["duet"][4] for m in metrics) > 0
    assert s["seq"][11] > 200 and not any(s["seq"][12:14])
    assert not s["engine"][3] and not any(
        s[k] for k in ("miss", "over", "under", "drops", "bad", "late")
    ), s
