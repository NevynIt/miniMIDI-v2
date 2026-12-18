"""Real, idle Ensemble board required. Check raw MIDI on both USB cables and DTR loss."""

import json
import subprocess as sp
import sys
import time
from contextlib import ExitStack
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from console import Console

with Console() as c:
    s = c.send("status")
    assert s["engine"][:2] == [0, 1] and "images" in s and not s["streams"] and not s["duet"][4]
    assert s["images"] == [0] * (4 if "show" in s else 3), "Boot the factory image before this test"
    if "show" in s:
        # A long command lets the alarm service USB in the background. The
        # next packet must make progress even without periodic audio traffic.
        latencies = []
        try:
            for _ in range(10):
                c.send("show 0")
                t = time.monotonic()
                c.send("halt")
                latencies.append(time.monotonic() - t)
            print("Worst idle halt after loading a set, ms", round(max(latencies) * 1000, 2))
            assert max(latencies) < 0.25
        finally:
            c.send("quiet")
    c.send("normal")
    c.send("song 0")
    c.send("start")
    c.send("key 1 60 110")
    time.sleep(0.08)
    s = c.send("status")
    assert s["duet"][2] and s["seq"][1]
    board = c.board
# Simulate closing the browser while holding a key. Linux drops DTR when the last fd closes.
time.sleep(0.7)
with Console() as c, ExitStack() as stack:
    assert c.board == board
    try:
        s2 = c.send("status")
        print("DTR", s["duet"][2], s2["duet"][2], s["seq"][3], s2["seq"][3], flush=True)
        assert not s2["duet"][2] and s2["seq"][1] and s2["seq"][3] != s["seq"][3]
        c.send("take 6")
        c.send("key 1 61 95")
        time.sleep(0.16)
        c.send("key 1 61 0")
        time.sleep(0.16)
        c.send("take 0")
        grid = json.loads(c.send("score grid 6 0"))
        assert grid["passes"] and grid["lanes"][5][6]
        c.send("undo 6")
        assert not json.loads(c.send("score grid 6 0"))["lanes"][5][6]
        print("Overdub and undo passed")
        c.send("halt")
        outs = [Path("build") / f"ensemble-cable{i}.raw" for i in range(2)]
        ports = [["amidi", "-p", board["pcm"] + f",{i}"] for i in range(2)]
        procs = []
        for port, path in zip(ports, outs):
            proc = stack.enter_context(sp.Popen([*port, "-r", path, "-t", "4"]))
            procs.append(proc)
            stack.callback(proc.terminate)
        time.sleep(0.12)

        def midi(port, data):
            sp.run([*ports[port], "-S", data], check=True)
            time.sleep(0.08)

        c.send("clear")
        c.send("harmony 1")
        c.send("wire 1 17")
        midi(0, "90 3c 5a")
        midi(1, "90 30 55 90 37 68")
        s = c.send("status")
        print("Two cables", s["duet"], s["midi"])
        assert s["duet"][2:4] == [2, 3], s
        midi(0, "b0 01 7f")
        midi(0, "80 3c 00")
        midi(1, "80 30 00 80 37 00")
        time.sleep(0.3)
        s = c.send("status")
        assert (
            s["midi"] == [3, 4]
            and not any(s["duet"][2:4])
            and not s["engine"][3]
            and not s["drops"]
        ), s
        for proc in procs:
            proc.terminate()
            proc.wait(timeout=1)
        a, b = [path.read_bytes() for path in outs]
        print("A", a.hex(" "), "B", b.hex(" "))
        assert all(
            bytes.fromhex(m) in a for m in ("90 3e", "90 42", "90 45", "80 42", "90 41", "80 41")
        )
        assert bytes.fromhex("90 30 55 90 37 68 80 30 00 80 37 00") in b
    finally:
        c.send("normal")
        c.send("song 1")
        c.send("quiet")
