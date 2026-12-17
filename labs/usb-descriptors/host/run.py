#!/usr/bin/env python3
"""Duplex USB stress run. The optional JSONL trace contains one observation per second."""

import argparse
import contextlib
import hashlib
import json
import platform
import subprocess
import sys
import time
from datetime import UTC, datetime
from pathlib import Path

from console import Console

ROOT = Path(__file__).resolve().parents[1]


def cpu(s, i):
    active, total, _, _ = s["core" + str(i)]
    return round(active * 100 / max(total, 1), 2)


def run(
    seconds=5,
    depth=3,
    period=96,
    periods=8,
    load0=0,
    load1=0,
    sliced=0,
    midi=True,
    progress=None,
    diagnostics=True,
):
    if not (
        1 <= seconds <= 3600
        and 2 <= depth <= 12
        and 48 <= period <= 4096
        and 2 <= periods <= 64
        and 0 <= load0 <= 980
        and 0 <= load1 <= 1500
    ):
        raise ValueError("Run settings out of range")
    with Console() as c:
        if c.send("status")["streams"]:
            raise ValueError("Close active audio streams before testing")

        def load():
            c.send(f"load {load0} {load1} {sliced}")

        c.send("quiet")
        c.send("depth " + str(depth))
        c.send("loop 1")
        c.send("echo " + str(int(midi)))
        c.send("clear")
        time.sleep(0.015)
        device = c.send("status")
        load()
        start = time.monotonic()
        cmd = [
            str(ROOT / "build/probe"),
            c.board["pcm"],
            str(seconds),
            str(device["channels"]),
            str(period),
            str(periods),
            str(len(device["midi"]) if midi else 0),
        ]
        meta = {
            "board": c.board,
            "date": datetime.now(UTC).isoformat(),
            "kernel": platform.release(),
            "request": [seconds, depth, period, periods, load0, load1, sliced, int(midi)],
            "diagnostics": diagnostics,
        }
        uf2 = ROOT / "build" / ("duet" if "duet" in device else "pico") / "mm_usb.uf2"
        if uf2.exists():
            meta["local_uf2_sha256"] = hashlib.sha256(uf2.read_bytes()).hexdigest()
        last = None
        trace = {}
        try:
            with (
                subprocess.Popen(
                    cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True
                ) as proc,
                contextlib.ExitStack() as cleanup,
            ):
                cleanup.callback(proc.kill)
                for line in proc.stdout:
                    trace = json.loads(line)
                    if trace["final"]:
                        break
                    if diagnostics or trace["elapsed"] >= seconds - 0.1:
                        last = c.send("status")
                    if (load0 or load1) and time.monotonic() - start > 8:
                        load()
                        start = time.monotonic()
                    if progress:
                        progress({"host": trace, "pico": last})
                code = proc.wait(timeout=4)
                message = proc.stderr.read().strip()
            after = c.send("status")
        finally:
            c.send("quiet")
        if last is None:
            last = after
        passed = (
            code == 0
            and trace.get("final")
            and last["streams"] == 3
            and not any(last[k] for k in ("under", "over", "bad", "drops", "miss", "late"))
            and (not midi or all(last["midi"]))
            and last["load"] == [load0, load1]
        )
        return dict(
            **meta,
            exitCode=code,
            host=trace,
            pico=last,
            afterStop=after,
            passed=bool(passed),
            error=message,
            avg=[cpu(last, i) for i in range(2)],
            peak=[last["core" + str(i)][2] / 10 for i in range(2)],
            alignment_ms=round(trace["offset"] / 48, 3) if trace.get("offset", -1) >= 0 else None,
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name, val in [
        ("seconds", 5),
        ("depth", 3),
        ("period", 96),
        ("periods", 8),
        ("load0", 0),
        ("load1", 0),
    ]:
        parser.add_argument("--" + name, type=int, default=val)
    parser.add_argument("--sliced", action="store_true")
    parser.add_argument("--no-midi", dest="midi", action="store_false")
    parser.add_argument("--no-poll", dest="diagnostics", action="store_false")
    parser.add_argument("--trace")
    args = vars(parser.parse_args())
    args["sliced"] = int(args["sliced"])
    target = args.pop("trace")
    with open(target, "w") if target else contextlib.nullcontext() as log:

        def report(row):
            if log:
                print(json.dumps(row), file=log, flush=True)

        result = run(**args, progress=report)
        print(json.dumps(result), flush=True)
        sys.exit(0 if result["passed"] else 1)
