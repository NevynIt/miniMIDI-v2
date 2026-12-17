"""Exercise both MIDI directions, stereo USB and the Duet score on an idle board."""

import json
import os
import select
import subprocess as sp
import time
import wave
from array import array
from contextlib import ExitStack

from console import Console
from run import ROOT, cpu

work = ROOT / "build"
work.mkdir(exist_ok=True)


def line(c, cmd, seconds=0.14):
    os.write(c.fd, (cmd + "\n").encode())
    time.sleep(seconds)
    data = b""
    while select.select([c.fd], [], [], 0.02)[0]:
        chunk = os.read(c.fd, 4096)
        if not chunk:
            raise OSError("Disconnected")
        data += chunk
    print(cmd, data, flush=True)
    return data


def result(c):
    s = c.send("status")
    s["cpuPercent"] = [cpu(s, i) for i in range(2)]
    print(s, flush=True)
    return s


with Console() as c, ExitStack() as stack:
    s = c.send("status")
    assert "duet" in s and not s["streams"] and not s["engine"][0]
    stack.callback(c.send, "quiet")
    dev = c.board["pcm"]

    def start(args):
        p = stack.enter_context(sp.Popen(args))
        stack.callback(p.kill)
        return p

    def midi(i, data):
        sp.run(["amidi", "-p", f"{dev},{i}", "-S", data], check=True)

    opts = [
        "-q",
        "-D",
        dev,
        "-c2",
        "-fS16_LE",
        "-r48000",
        "-traw",
        "--period-size=48",
        "--buffer-size=1536",
    ]
    marker = array("h", [v for i in range(2048) for v in (i, -i)]).tobytes()
    stim = work / "stim.raw"
    stim.write_bytes(bytes(38400) + marker + bytes(192000 * 17))
    raw = work / "duet.raw"
    c.send("engine 1")
    rec = start(["arecord", *opts, "-d15", raw])
    play = start(["aplay", *opts, stim])
    time.sleep(0.6)
    c.send("fx 2 88")
    c.send("clear")
    midi(0, "C0 01 B0 4A 55 90 3C 58 90 40 56")
    midi(1, "C0 03 90 30 55 90 37 50")
    time.sleep(0.4)
    s = c.send("status")
    assert s["duet"][:4] == [1, 3, 2, 2] and s["knobs"][0] & 127 == 85, s
    line(c, "lua")
    assert b"42" in line(c, "?6*7")
    assert b"Spark" in line(c, "?mm.dsp.patch(1,2)")
    line(c, "exit")
    time.sleep(2)
    held = result(c)
    assert held["duet"][:4] == [2, 3, 2, 2]
    midi(0, "80 3C 00 80 40 00")
    midi(1, "80 30 00 80 37 00")
    time.sleep(0.8)
    paths = [work / f"out{i}.midraw" for i in range(2)]
    readers = [
        start(["amidi", "-p", f"{dev},{i}", "-r", path, "-t", "10"]) for i, path in enumerate(paths)
    ]
    time.sleep(0.2)
    c.send("clear")
    assert b"Duet complete" in line(c, "run /flash/duet.lua", 8.4)
    score = result(c)
    assert rec.wait(timeout=6) == 0 and play.poll() is None
    for p in readers:
        p.terminate()
        p.wait()
    data = raw.read_bytes()
    assert data.find(marker) >= 0
    for path, count in zip(paths, [64, 16]):
        packets = path.read_bytes()
        # USB may have buffered events from before the recorder opened.
        packets = packets[packets.rindex(bytes([192, 0])) :]
        print(path, len(packets), packets[:20])
        assert packets.count(b"\x90") == packets.count(b"\x80") == count
        assert all(bytes([192, i]) in packets for i in range(4))
    music = data[192000 * 4 :]
    samples = array("h", music)
    onset = next(i for i, v in enumerate(samples) if abs(v) > 80) // 2
    music = music[max(0, onset - 2400) * 4 : (onset + 368000) * 4]
    with wave.open(str(work / "duet.wav"), "wb") as out:
        out.setparams((2, 2, 48000, 0, "NONE", ""))
        out.writeframes(music)
    assert max(samples) > 500 and samples[::2] != samples[1::2]
    for s in [held, score]:
        assert (
            not any(s[k] for k in ("miss", "under", "over", "bad", "drops", "late"))
            and not s["engine"][3]
        )
    (work / "duet-results.json").write_text(
        json.dumps({"held": held, "score": score}, indent=2) + "\n"
    )
