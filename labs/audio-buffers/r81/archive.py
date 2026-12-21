"""Recompute R81 measurements and the served replay from unmodified probe dumps."""

import sys
import hashlib
import json
from pathlib import Path
from collections import Counter

import trial as t
import analyze as common
from judge import need, ABC, REC, read

HERE = Path(__file__).resolve().parent
RESULTS = HERE / "results"
REPLAY = RESULTS / "replay.json"
MATRICES = {
    "split": t.SPLIT,
    "isolated": t.QUALIFY,
    "bounded": t.SPLIT + t.QUALIFY + t.SHARED,
}


def verify(items, tests):
    need(
        set(items) == {c + "/" + fn for c in tests for fn in ["manifest.json", *ABC]},
        "unexpected archive contents",
    )
    return {c: common.one(c, items, t) for c in tests}


def record(mode, source):
    tests = MATRICES[mode]
    archive = RESULTS / (mode + ".tar.xz")
    items = common.load(source, tests)
    verify(items, tests)
    common.pack(items, archive)
    need(items == common.unpack(archive), "archive mismatch")
    print(mode, len(tests), "cases", hashlib.sha256(archive.read_bytes()).hexdigest())


def gaps(frames, rx):
    # The next sync after the very last frame does not exist in this
    # burst. Score the final idle bits but count only actual handoffs.
    signals = ["".join(f"{int(w,16):032b}" for w in rx[b]) for b in ABC]
    changes = Counter()
    held = opposite = 0
    last, until = None, 0
    for i, parts in enumerate(frames):
        for off, width, b, *_ in parts:
            pos = i * 256 + off
            if last is not None and b != last:
                changes[last + b, pos - until] += 1
                held += all(len(set(v[until - 1 : pos])) == 1 for v in signals)
                opposite += signals[0][until - 1] != signals[0][pos]
            last, until = b, pos + width
    return changes, held, opposite


def summarize(items, checked):
    sessions = {}
    totals = {}
    for case in t.SHARED:
        data = checked[case][-1]
        parts = data["frames"]
        manifest = json.loads(items[case + "/manifest.json"])
        votes = [manifest["phases"][1]["stats"][b]["yes"] for b in ABC]
        grant = [manifest["phases"][2]["stats"][b]["ok"] for b in ABC]
        positions = [data["boards"][b]["enabled"] for b in ABC]
        rx = {}
        for b in ABC:
            raw = items[case + "/" + b][3 * REC + 32000 :]
            rx[b] = [f"{v:08x}" for v in read(raw, 0)]
        guard, counts, tail = t.layout(case)
        sessions[case] = dict(
            gap=guard,
            counts=counts,
            extra=tail,
            enabled=positions,
            votes=votes,
            grant=grant,
            frames=parts,
            wire=rx,
        )
        if case[1] != "P":
            continue
        shifts, held, opposite = gaps(parts, rx)
        need(
            {h for (_, h) in shifts} == {guard}
            and sum(shifts.values()) == 35
            and len(shifts) == 6,
            "missing change",
        )
        need(sum(positions) == 12 * (256 - guard * 3), "wrong payload")
        samples = sum(item[1] == 16 for f in parts for item in f)
        need(samples == sum(counts) * 12, "channel count")
        need(
            all(p[-1][0] + p[-1][1] == 256 - guard for p in parts),
            "missing blank clocks at wrap",
        )
        row = totals.setdefault(
            guard, dict(frames=0, hops=Counter(), samples=0, rx=0, held=0, opposite=0)
        )
        row["frames"] += len(parts)
        row["hops"].update({direction: n for (direction, _), n in shifts.items()})
        row["samples"] += samples
        row["rx"] += samples * 3
        row["held"] += held
        row["opposite"] += opposite
    return dict(totals=totals, trials=sessions)


def replay():
    for mode, cases in MATRICES.items():
        path = RESULTS / (mode + ".tar.xz")
        items = common.unpack(path)
        checked = verify(items, cases)
        print(
            mode,
            len(checked),
            "cases",
            sum(map(len, items.values())),
            "bytes",
            hashlib.sha256(path.read_bytes()).hexdigest(),
        )
        if mode in ["bounded", "isolated"]:
            print(
                "Isolated OE rise counts",
                [(c, checked[c][0]["boards"][c[1]]["pulses"]) for c in t.QUALIFY],
            )
    data = summarize(items, checked)
    for gap, total in data["totals"].items():
        print(gap, "bits", total)
    return json.dumps(data, separators=(",", ":")) + "\n"


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--pack":
        record(sys.argv[2], Path(sys.argv[3]))
        if sys.argv[2] == "bounded":
            REPLAY.write_text(replay())
    else:
        need(REPLAY.read_text() == replay(), "replay is stale")
