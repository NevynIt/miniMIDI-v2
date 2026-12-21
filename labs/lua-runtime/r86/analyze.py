"""Aggregate paced host timing. All raw timings are nanoseconds from steady_clock."""

import csv
import hashlib
import json
import math
import statistics
from pathlib import Path

build = Path("build-r86")
folder = build / "timing"


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f))


def pct(values, q):
    return sorted(values)[math.ceil(len(values) * q) - 1]


def stats(rows):
    us = lambda n: round(n / 1000, 3)
    turns = [r["k2_ns"] for r in rows if r["k2_ns"] >= 0]
    elapsed = [r["work_ns"] for r in rows]
    jitter = [abs(r["jitter"]) for r in rows if r["block"]]
    pauses = [r["gc_max_ns"] for r in rows if r["gc_max_ns"]]
    return {
        "blocks": len(rows),
        "midi": sum(r["midi"] for r in rows),
        "calls": sum(r["calls"] for r in rows),
        "work_p50": us(statistics.median(elapsed)),
        "work_p99": us(pct(elapsed, 0.99)),
        "work_max": us(max(elapsed)),
        "render_max": us(max(r["render_ns"] for r in rows)),
        "jitter_p99": us(pct(jitter, 0.99)),
        "jitter_max": us(max(jitter)),
        "late_max": us(max(r["late"] for r in rows)),
        "misses": sum(r["miss"] for r in rows),
        "already_late": sum(r["late"] * 750 >= 10**9 for r in rows),
        "work_over": sum(x * 750 > 10**9 for x in elapsed),
        "turn_p50": us(statistics.median(turns)),
        "turn_p99": us(pct(turns, 0.99)),
        "turn_max": us(max(turns)),
        "gc_steps": sum(r["steps"] for r in rows),
        "gc_full": sum(r["full"] for r in rows),
        "gc_max": us(max(pauses, default=0)),
    }


runs = read(folder / "runs.csv")
assert len(runs) == 15
baseline = (folder / "bare-1.pcm").read_bytes()
assert len(baseline) == 3600 * 64 * 2
summaries = {}
report = []
misses = []
for mode in ["bare", "dormant", "parked", "live", "churn"]:
    allrows = []
    selected = [r for r in runs if r["mode"] == mode]
    assert len(selected) == 3
    for run in selected:
        prefix = folder / (mode + "-" + run["repeat"])
        assert prefix.with_suffix(".pcm").read_bytes() == baseline
        rows = [
            {k: int(v) for k, v in row.items()}
            for row in read(prefix.with_suffix(".csv"))
        ]
        assert (
            len(rows) == 3600 and run["hash"] == "739dbc3c" and run["edits"] == "1428"
        )
        for i, r in enumerate(rows):
            assert r["block"] == i
            r["late"] = r["start_ns"] - i * 10**9 // 750
            r["jitter"] = r["late"] - rows[i - 1]["late"] if i else 0
            r["miss"] = r["start_ns"] + r["work_ns"] > (i + 1) * 10**9 // 750
            if r["miss"]:
                misses.append(
                    {
                        "mode": mode,
                        "repeat": run["repeat"],
                        "block": i,
                        "remaining_ns": (i + 1) * 10**9 // 750 - r["start_ns"],
                        "work_ns": r["work_ns"],
                        "midi": r["midi"],
                        "calls": r["calls"],
                        "gc_max_ns": r["gc_max_ns"],
                    }
                )
        assert sum(r["k2_ns"] >= 0 for r in rows) == 1044
        m = stats(rows)
        assert m["midi"] == 1884 and m["calls"] == (
            1044 if mode in ["live", "churn"] else 0
        )
        report.append({**run, **m})
        allrows += rows
    summaries[mode] = {
        **stats(allrows),
        **{
            field: max(int(r[field]) for r in selected)
            for field in (
                "setup_peak",
                "initial",
                "contexts",
                "heap_peak",
                "final",
                "setup_ns",
                "close_ns",
            )
        },
    }
    m = summaries[mode]
    print(
        mode,
        *(
            str(k) + "=" + str(m[k])
            for k in (
                "jitter_p99",
                "work_p50",
                "work_max",
                "misses",
                "already_late",
                "turn_p50",
                "turn_p99",
                "gc_steps",
                "gc_max",
            )
        ),
    )
assert summaries["churn"]["gc_steps"] > 0
with (build / "misses.csv").open("w") as f:
    writer = csv.DictWriter(
        f,
        fieldnames=[
            "mode",
            "repeat",
            "block",
            "remaining_ns",
            "work_ns",
            "midi",
            "calls",
            "gc_max_ns",
        ],
        lineterminator="\n",
    )
    writer.writeheader()
    writer.writerows(misses)
with (build / "runs.csv").open("w") as f:
    writer = csv.DictWriter(f, fieldnames=report[0].keys(), lineterminator="\n")
    writer.writeheader()
    writer.writerows(report)
(build / "summary.json").write_text(
    json.dumps(
        {
            "rate": 48000,
            "frames": 64,
            "passes": 3,
            "pcm_sha256": hashlib.sha256(baseline).hexdigest(),
            "pcm_bytes": len(baseline),
            "profiles": summaries,
        },
        indent=2,
    )
    + "\n"
)
