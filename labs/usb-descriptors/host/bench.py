#!/usr/bin/env python3
"""Replay individual workloads, queue sweeps and controlled overload trials."""

import argparse
import json
import subprocess
import time
from pathlib import Path

from capture import PITCH, tones
from console import Console
from run import ROOT, cpu, run


def sample(name, seconds):
    with Console() as c:
        c.send("quiet")
        c.send("depth 3")
        count = c.send("status")["channels"]
        cmd = None
        if name == "MIDI":
            c.send("echo 1")
            cmd = [
                str(ROOT / "build/probe"),
                "midi",
                c.board["pcm"],
                str(seconds + 1),
                str(len(c.send("status")["midi"])),
            ]
        if name in ["Tones", "Capture", "Playback"]:
            output = name == "Playback"
            if name == "Tones":
                for ch in range(count):
                    c.send(f"tone {ch + 1} {PITCH[ch]}")
                c.send(f"tones {(1 << count) - 1}")
            cmd = [
                "aplay" if output else "arecord",
                "-D",
                c.board["pcm"],
                "-q",
                "-r48000",
                "-c",
                str(count),
                "-f",
                "S16_LE",
                "-t",
                "raw",
                "-d",
                str(seconds + 1),
            ]
            if output:
                cmd.append("/dev/zero")
        proc = None
        midi = None
        try:
            if cmd:
                proc = subprocess.Popen(
                    cmd,
                    stdout=subprocess.PIPE if name == "MIDI" else subprocess.DEVNULL,
                    stderr=subprocess.PIPE,
                    text=True,
                )
            time.sleep(0.25)
            c.send("clear")
            time.sleep(seconds)
            s = c.send("status")
            if proc:
                out, err = proc.communicate(timeout=4)
                if proc.returncode or err:
                    raise RuntimeError(f"{name} failed {err}")
                if name == "MIDI":
                    midi = json.loads(out)
                    assert all(s["midi"])
            if name in ["Tones", "Capture"]:
                assert s["streams"] == 1 and s["tx"] > 0
            elif name == "Playback":
                assert s["streams"] == 2 and s["rx"] > 0
            else:
                assert not s["streams"]
        finally:
            if proc and proc.poll() is None:
                proc.kill()
                proc.wait()
            c.send("quiet")
        return {
            "avg": [cpu(s, i) for i in range(2)],
            "peak": [s["core" + str(i)][2] / 10 for i in range(2)],
            "pico": s,
            "verify": midi,
        }


def workloads(seconds):
    data = {}
    for name in ["Idle", "Tones", "Playback", "Capture", "MIDI"]:
        data[name] = sample(name, seconds)
    for name, midi, poll in [
        ("Duplex", False, False),
        ("Duplex + MIDI", True, False),
        ("Duplex + MIDI + CDC", True, True),
    ]:
        data[name] = run(seconds, 3, 48, 32, midi=midi, diagnostics=poll)
    with Console() as c:
        t = tones(c, ROOT / "build/tones.wav")
        for ch in t["channels"]:
            del ch["wave"]
    return {"workloads": data, "tones": t}


def latency(seconds):
    # Repeat the shortest candidates across independent starts. Then vary one
    # parameter at a time, keeping 1536 frames for the 96-frame period.
    points = [(2, 48, 32), (3, 48, 32)] * 3
    points += [(4, 48, 32), (8, 48, 32), (2, 48, 8), (3, 48, 8), (3, 96, 16)]
    rows = []
    for depth, period, count in points:
        r = run(seconds, depth, period, count, load1=900)
        rows.append(
            {
                "depth": depth,
                "period": period,
                "periods": count,
                "ms": r["alignment_ms"],
                "passed": r["passed"],
                "detail": r,
            }
        )
    return rows


def failure(r):
    if r["error"]:
        return r["error"]
    if r["host"].get("wrong"):
        return "Audio mismatch"
    if r["host"].get("stale"):
        return "Stale audio"
    if r["host"].get("sent") != r["host"].get("received") or r["pico"]["drops"]:
        return "MIDI loss"
    if r["pico"]["bad"]:
        return "Malformed packet"
    if r["pico"]["miss"]:
        return "Missed audio deadline"
    if r["pico"]["under"] or r["pico"]["over"]:
        return "Queue error"
    if r["pico"]["late"]:
        return "Long callback gap"
    return "Check trace"


def loads(seconds):
    # The board drops the artificial load after 15 s unless the host renews it.
    rows = []
    for mode, values in [
        ("Core 1 · block", [900, 1100, 1200, 1280, 1300, 1320, 1330, 1350]),
        ("Core 0 · burst", [100, 200, 300, 400, 500, 600, 700, 800, 900, 980]),
        ("Core 0 · sliced", [100, 200, 300, 400, 500, 600, 700, 800, 900, 980]),
    ]:
        for v in values:
            audio = mode.startswith("Core 1")
            result = run(
                seconds, 3, 48, 32, 0 if audio else v, v if audio else 0, int("sliced" in mode)
            )
            rows.append(
                {
                    "mode": mode,
                    "us": v,
                    "passed": result["passed"],
                    "failure": "" if result["passed"] else failure(result),
                    "detail": result,
                }
            )
            print(mode, v, rows[-1]["failure"] or "OK", flush=True)
            if not result["passed"]:
                break
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("suite", choices=["workloads", "latency", "loads"])
    parser.add_argument("--seconds", type=int, default=5, choices=range(2, 121), metavar="N")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    output = args.out or ROOT / ("build/" + args.suite + ".json")
    result = {"workloads": workloads, "latency": latency, "loads": loads}[args.suite](args.seconds)
    output.write_text(json.dumps(result, indent=2) + "\n")
    print(output)
