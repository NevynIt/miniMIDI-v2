"""Measure the six Studio sets over stereo USB and capture the physical return."""

import argparse
import json
import os
import select
import subprocess as sp
import time
from array import array
from pathlib import Path

from console import Console
from run import cpu


class Studio(Console):
    def ready(self):
        assert (
            self.board["product"] == "miniMIDI Studio"
            and self.board["serial"] == "5044187858B16B0C"
            and self.board["port"] == "3-1"
        )
        s = self.ask("status")
        assert s["engine"][1] and not (s["streams"] or s["engine"][0] or s["duet"][4])

    def ask(self, cmd):
        os.write(self.fd, ("@" + cmd + "\n").encode())
        data = b""
        until = time.monotonic() + 3
        while time.monotonic() < until and select.select([self.fd], [], [], 3)[0]:
            chunk = os.read(self.fd, 4096)
            if not chunk:
                break
            data += chunk
            if b"\x1e" in data and b"\n" in data.split(b"\x1e")[-1]:
                response = data.split(b"\x1e")[-1].strip().split(b"\n")[0]
                if response == b"OK":
                    return
                if response.startswith(b"{"):
                    return json.loads(response)
                break
        raise RuntimeError(cmd[:64], data[:128])

    def restore(self, data):
        self.ask(f"project {len(data)}")
        try:
            for i in range(0, len(data), 300):
                self.ask(f"part {i} " + data[i : i + 300].hex())
            self.ask("recall")
        finally:
            self.ask("cancel")

    def install(self, n, data):
        self.ask(f"upload {n} {len(data)}")
        for pos in range(0, len(data), 240):
            self.ask(f"chunk {pos} " + data[pos : pos + 240].hex())
        self.ask("install")


def measure(c, index, seconds):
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
    raw = Path(f"build/set-{index}.raw")
    trace = []
    with (
        sp.Popen(["arecord", *opts, "-d" + str(seconds + 2), raw]) as rec,
        sp.Popen(["aplay", *opts, "-d" + str(seconds + 3), "/dev/zero"]) as play,
    ):
        time.sleep(0.38)
        c.ask(f"show {index}")
        time.sleep(0.09)
        c.ask("clear")
        start = time.monotonic()
        for i in range(4 * seconds):
            time.sleep(max(0.001, start + 0.25 * (i + 1) - time.monotonic()))
            if index == 0 and i in (12, 29, 38):
                c.ask("scene " + str({12: 1, 29: 2, 38: 0}[i]))
            if index == 0 and i % 2 == 0:
                c.ask(f"cc 1 74 {25 + abs(8 - i % 16) * 10}")
            s = c.ask("status")
            s["cpuPercent"] = [cpu(s, j) for j in range(2)]
            trace.append(s)
            c.ask("score grid 5 0")
        c.ask("halt")
        rec.wait(timeout=4)
        play.terminate()
    c.ask("quiet")
    pcm = array("h", raw.read_bytes())
    summary = {
        k: s[k]
        for k in (
            "cpuPercent",
            "maxBlockUs",
            "miss",
            "late",
            "under",
            "over",
            "drops",
            "bad",
            "engine",
            "gapUs",
        )
    }
    summary["peak"] = [max(map(abs, pcm[i::2])) for i in range(2)]
    summary["clipped"] = sum(x in (-32768, 32767) for x in pcm)
    summary["voices"] = max(t["duet"][2] + t["duet"][3] for t in trace)
    summary["routing"] = s["seq"][12:14]
    print(index, summary, flush=True)
    Path(f"build/set-{index}.json").write_text(json.dumps(trace, indent=2) + "\n")
    assert min(summary["peak"]) > 500 and s["streams"] == 3
    return summary


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("sets", type=int, nargs="*")
    ap.add_argument("--seconds", type=int)
    args = ap.parse_args()
    if any(n not in range(6) for n in args.sets) or args.seconds is not None and args.seconds < 1:
        ap.error("choose sets 0..5 and a positive duration")
    with Studio() as c:
        c.ready()
        results = {}
        try:
            for i in args.sets or range(6):
                results[i] = measure(c, i, args.seconds or [16, 17, 35, 17, 21, 19][i])
        finally:
            c.ask("quiet")
        Path("build/perform.json").write_text(json.dumps(results, indent=2) + "\n")
