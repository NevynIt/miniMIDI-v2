"""Summarize cumulative hardware counters. Fail on missing evidence or any gap."""

import argparse
from collections import defaultdict
import json
from pathlib import Path
import re


def require(condition, line):
    if not condition:
        raise ValueError(f"Incomplete or failed measurement: {line}")


def summarize(text, minutes=30):
    boards = defaultdict(list)
    pc_events = loops = iso = ram = iso_us = 0
    pc_peak = loop_peak = 0
    for line in text.splitlines():
        if "stats TDM" in line:
            rows = re.findall(
                r"([ABC]) frames=(\d+) bad=(\d+) seq=(\d+) lost=(\d+) peak=(\d+)", line
            )
            require(
                len(rows) == 2 and "fifo=00000000" in line and "hz=48000 " in line, line
            )
            (dest,) = set("ABC") - {r[0] for r in rows}
            values = dict(re.findall(r"(since_us|pause)=(\d+)", line))
            sample = {"us": int(values["since_us"]), "pause": int(values["pause"])}
            for source, frames, bad, seq, lost, peak in rows:
                require(bad == seq == lost == "0" and 0 < int(peak) < 1024, line)
                sample[source] = int(frames)
                if boards[dest]:
                    require(boards[dest][-1][source] < int(frames), line)
                sample["peak"] = max(sample.get("peak", 0), int(peak))
            boards[dest].append(sample)
        elif "iso 3 " in line:
            data = dict(re.findall(r"(\w+)=(\d+)", line))
            ms = int(line.split("iso 3 ")[1].split()[0])
            require(
                "alt=1/1" in line
                and all(data[k] == str(ms) for k in ("in", "out", "sof")),
                line,
            )
            require(
                all(
                    data[k] == "0"
                    for k in ("missing", "failed", "late", "repeated", "skew")
                ),
                line,
            )
            require(data["min"] == data["max"] == "96" and data["closed"] == "1", line)
            iso += ms
            iso_us = max(iso_us, int(data["peak_us"]))
        elif " LOOP " in line:
            n, ok, peak = map(
                int,
                re.search(r"n=(\d+) correct=(\d+) us=\d+ max_us=(\d+)", line).groups(),
            )
            require(n == ok, line)
            loops += ok
            loop_peak = max(loop_peak, peak)
        elif "CDC verified." in line:
            pc_events += int(re.search(r"(\d+) events", line)[1])
            pc_peak = max(pc_peak, float(line.split("worst=")[1]))
        elif "replay " in line:
            require(
                "RAM frames=2048 hash=0f8ff5c5 midi=64/64/384 active=0 bad=0" in line,
                line,
            )
            ram += 1
        elif " usb USB " in line:
            require("lost=0 " in line and "mount=1 " in line, line)
        elif (
            "All six clean False" in line
            or "STOP FAILED" in line
            or "Traceback" in line
        ):
            raise ValueError(line)
    require(min(pc_events, loops, iso, ram) > 0, "missing mixed load")
    require(
        set(boards) == set("ABC") and len({len(v) for v in boards.values()}) == 1,
        "missing receiver",
    )
    summary = {}
    for dest in sorted(boards):
        rows = boards[dest]
        first, last = rows[0], rows[-1]
        delta = last["us"] - first["us"]
        require(delta >= minutes * 60 * 1e6, dest)
        paths = {s: last[s] for s in sorted(set("ABC") - {dest})}
        rate = sum(last[s] - first[s] for s in paths) * 500000 / delta
        summary[dest] = dict(
            paths=paths,
            seconds=round(delta / 1e6, 3),
            maxPauseUs=max(x["pause"] for x in rows),
            queueFrames=max(x["peak"] for x in rows),
            localRateHz=round(rate, 3),
        )
    return dict(
        receivers=summary,
        checkpoints=len(boards["A"]),
        ramReplays=ram,
        pcEvents=pc_events,
        pcMaxMs=pc_peak,
        loopPackets=loops,
        loopMaxUs=loop_peak,
        isoPacketsEach=iso,
        isoMaxUs=iso_us,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("log", type=Path)
    p.add_argument("--minutes", default=30, type=int)
    args = p.parse_args()
    print(json.dumps(summarize(args.log.read_text(), args.minutes), indent=2))
