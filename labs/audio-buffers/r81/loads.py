"""Recompute the marker timing and continuous test results offline."""

import hashlib
import json
import sys
import archive as a
import long as sweep
import dense
import aligned
from trial import ABC, layout, need

HERE = a.RESULTS
SUMMARY = HERE / "loads.json"
SUITES = {
    "stream": (sweep, sweep.SPLIT + sweep.QUALIFY + sweep.SHARED),
    "trigger": (dense, ["SP0854"]),
    "pilot": (dense, dense.PILOT),
    "withdrawal": (dense, dense.SPLIT + dense.QUALIFY + ["GP1107", "GP1118"]),
    "repro": (dense, dense.REPRO),
    "pad-rate": (aligned, aligned.INITIAL + aligned.QUALIFY[:3]),
    "pad-check": (aligned, aligned.QUALIFY),
    "aligned": (aligned, aligned.SPLIT + aligned.QUALIFY + aligned.SHARED),
}


def observations(name, cases, spec, out):
    path = HERE / (name + ".tar.xz")
    raw = a.common.unpack(path)
    need(
        set(raw) == {c + "/" + key for c in cases for key in ["manifest.json", *ABC]},
        "capture inventory",
    )
    for c in cases:
        if name == "withdrawal" and c == "GP1118":
            # The failing frame interrupted DMA. Do not treat the incomplete
            # prefix, checksums or parked status as a successful capture.
            report = json.loads(raw[c + "/manifest.json"])
            need(
                "rejection" in report and report["image"] == dense.IMAGE,
                "missing interruption",
            )
            failing = report["phases"][-1]
            for b in ABC:
                v = failing["load"][b]
                need(
                    v == failing["stats"][b]["load"]
                    and v["checked"] == v["frame"] == 3285
                    and v["errors"] == 1
                    and v["word"] == 6
                    and v["mask"] == 0x1111
                    and v["got"] == 0
                    and v["want"] == 0x1001,
                    "wrong failed word",
                )
            out["interruption"] = failing["load"]
            continue
        last = a.common.one(c, raw, spec)[-1]
        if c.startswith("I"):
            continue
        gap, counts, extra = layout(c)
        if c in dense.MARKERS:
            for observer, d in last["boards"].items():
                out["timing"].append(
                    dict(
                        source=name,
                        case=c,
                        observer=observer,
                        gap=gap,
                        lead=d["lead"],
                        handoffs=d["handoffs"],
                        pulses=d["pulses"],
                    )
                )
            continue
        if not sweep.duration(c):
            continue
        phase = json.loads(raw[c + "/manifest.json"])["phases"][-1]
        loads = phase["load"]
        need(
            all(loads[b] == phase["stats"][b]["load"] for b in ABC),
            "inconsistent counters",
        )
        first = loads["A"]["first"]
        width = last["frames"][0][0][1]
        frames = sweep.duration(c)
        orders = set()
        for row in last["frames"]:
            order = "".join(dict.fromkeys(r[2] for r in row))
            orders.add(order)
            need(
                tuple(
                    sum(v[0] > 0 and v[1] == 16 and v[2] == b for v in row)
                    for b in order
                )
                == counts,
                "PCM count",
            )
            need(row[-1][0] + row[-1][1] + gap == 256, "wrap guard")
        need(
            orders == {"ABC", "ACB"} if width == 32 else len(orders) == 1, "turn order"
        )
        trials = out["previous"] if name in ("withdrawal", "pad-rate") else out["runs"]
        key = name + "/" + c if trials is out["previous"] else c
        need(key not in trials, "duplicate trial")
        trials[key] = dict(
            source=name,
            sync=width,
            gap=gap,
            counts=counts,
            extra=extra,
            order=sorted(orders),
            frames=frames,
            wraps=(first + frames - 1) // (1 << width),
            boards=loads,
            prefix=last["frames"],
        )
    print(name, len(cases), "cases", hashlib.sha256(path.read_bytes()).hexdigest())


def recompute():
    out = dict(timing=[], runs={}, previous={})
    for name, (spec, cases) in SUITES.items():
        observations(name, cases, spec, out)
    for case, run in out["runs"].items():
        if run["source"] == "aligned":
            print(case, "early misses", [v["early"] for v in run["boards"].values()])
    for gap in (2, 1, 0):
        obs = [t for t in out["timing"] if t["gap"] == gap]
        spreads = {}
        for t in obs:
            for direction, pos, ticks in t["handoffs"]:
                spreads.setdefault(direction, []).append(ticks)
        print(
            gap,
            "bits",
            sum(map(len, spreads.values())),
            "observations",
            {k: min(v) for k, v in sorted(spreads.items())},
        )
    for width in (32, 16):
        for gap in (32, 16, 8, 4, 2, 1, 0):
            group = [
                r
                for c, r in out["runs"].items()
                if c.startswith("G") and r["sync"] == width and r["gap"] == gap
            ]
            if not group:
                continue
            frames = sum(r["frames"] for r in group)
            print(
                width,
                gap,
                len(group),
                "runs",
                frames,
                "frames",
                sum(r["wraps"] for r in group),
                "counter wraps",
                sum(r["frames"] * sum(r["counts"]) * 3 for r in group),
                "reads",
            )
    return json.dumps(out, separators=(",", ":")) + "\n"


if __name__ == "__main__":
    text = recompute()
    if sys.argv[1:] == ["--write"]:
        SUMMARY.write_text(text)
    else:
        need(SUMMARY.read_text() == text, "stale summary")
