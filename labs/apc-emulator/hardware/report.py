"""Reduce per-lamp statistics to a replayable text report. Offline only."""

import argparse
import hashlib
import json
from pathlib import Path
from statistics import median

HERE = Path(__file__).resolve().parent
TRACE = HERE.parent / "fixtures/hardware.json"
RESULTS = HERE / "observed.jsonl"
FRAMES = json.loads(TRACE.read_text())["frames"]
CORNERS = {"corner-2000": 0, "corner-4000": 7, "corner-6000": 32, "corner-8000": 39}


PAGE_CHANGES = [
    ("Patchbay", "Patchbay-layer", "coreRGB", 35, 1),
    ("Steps", "Steps-C4", "rimRGB", 25, 1),
    ("Steps-C4", "Lanes", "rimRGB", 25, -1),
    ("Patterns", "Patterns-B", "coreRGB", 39, -1),
    ("Mixer", "Mixer-50", "rimRGB", 24, -1),
    ("Sends", "Sends-echo", "coreRGB", 16, 1),
]


def reduce_log(path):
    rows = []
    for line in path.read_text().splitlines():
        raw = json.loads(line)
        shots = raw["observations"]
        name = raw["name"]
        row = dict(
            name=name,
            ack=raw["ack"],
            status=raw["status"],
            samples=[[s["time"], s["age"]] for s in shots],
            delta=[[max(rgb) for rgb in s["core"]] for s in shots],
        )
        if next((f for f in FRAMES if f["name"] == name and "page" in f), None):
            row["coreRGB"] = [s["core"] for s in shots]
            row["rimRGB"] = [s["rim"] for s in shots]
        if name in CORNERS:
            row["halo"] = [s["rim"][CORNERS[name]] for s in shots]
        if name == "custom-red":
            row["rgb"] = [s["core"][17:20] for s in shots]
        if "peaks" in shots[0]:
            row["peaks"] = [s["peaks"] for s in shots]
        rows.append(row)
    data = dict(
        run=path.name.split("-")[0],
        sha256=hashlib.sha256(TRACE.read_bytes()).hexdigest(),
    )
    return [data, *rows]


def check(rows):
    meta, *results = rows
    assert meta["sha256"] == hashlib.sha256(TRACE.read_bytes()).hexdigest()
    tx = 55  # initial clear
    last = int(meta["run"])
    for row, frame in zip(results, FRAMES, strict=True):
        assert row["name"] == frame["name"]
        tx += sum((len(msg) + 2) // 3 for msg in frame["messages"])
        assert (
            row["status"]
            == f"R20 C 5044187858B16B0C 09e8:004e tx={tx} fail=0 rx=0 over=0 err=0 in=0"
        )
        assert last < row["ack"]
        assert len(row["samples"]) == len(row["delta"]) == 2
        for (stamp, age), sample, hold in zip(
            row["samples"], row["delta"], (2100, 2850)
        ):
            assert stamp > last and stamp - row["ack"] >= hold - 1 and 0 <= age < 4000
            assert len(sample) == 40
            last = stamp
    print(
        "Run",
        meta["run"],
        len(results),
        "acknowledged states,",
        tx,
        "USB-MIDI packets including clear",
    )
    print(
        "Max frame age",
        max(age for row in results for stamp, age in row["samples"]),
        "ms",
    )
    return {row["name"]: row for row in results}


def compare(data):
    def values(name, n):
        return [s[n] for s in data[name]["delta"]]

    for name, pad in CORNERS.items():
        row = data[name]
        winners = [max(range(40), key=lambda i: s[i]) for s in row["delta"]]
        print(name, "expected", pad, "peaks", winners, "halo", row["halo"])
    gaps = []
    for pad in range(40):
        g = pad % 2 + 2 * ((pad // 8) % 2)
        other = max(max(values(f"positions-{x}", pad)) for x in range(4) if x != g)
        gaps.append(min(values(f"positions-{g}", pad)) - other)
    print("Group lead <= 5 counts", [(i, v) for i, v in enumerate(gaps) if v <= 5])
    for n in (4, 18, 30):
        print("Green", n, *[median(values(f"green-{m}", n)) for m in range(7)])
    print("Range", data["custom-red"]["rgb"])
    for name in ("dark", "dark-again", "pad-clear", "lamps-none", "clear"):
        print(name, "max", max(map(max, data[name]["delta"])))
    for before, after, key, pad, _ in PAGE_CHANGES:
        red = [[frame[pad][0] for frame in data[name][key]] for name in (before, after)]
        print(before, "to", after, pad, key, "red", red[0], "->", red[1])
    diffs = [
        abs(median(values("Sends-echo", n)) - median(values("Sends-repeat", n)))
        for n in range(40)
    ]
    print("Sends repeat · median", median(diffs), "max", max(diffs))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reduce", type=Path, help="read derived bench measurements")
    parser.add_argument("--save", type=Path, help="create a new summary file")
    args = parser.parse_args()
    rows = (
        reduce_log(args.reduce)
        if args.reduce
        else [json.loads(line) for line in RESULTS.read_text().splitlines()]
    )
    compare(check(rows))
    if args.save:
        with args.save.open("x") as f:
            for row in rows:
                print(json.dumps(row, separators=(",", ":")), file=f)
