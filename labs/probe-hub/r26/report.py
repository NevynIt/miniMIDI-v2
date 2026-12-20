"""Reduce retained timing samples. A busy peer is a model, never a board measurement."""
import gzip
import json
import math
import sys
from pathlib import Path
from statistics import median

out = Path("build/r26")
budget = 1e9 * 32 / 48000


def p99(times):
    return sorted(times)[math.ceil(len(times) * 0.99)-1]


def us(value):
    return round(value / 1000, 4)


def reduce(times, slack):
    return dict(p50=us(median(times)), p99=us(p99(times)), worst=us(max(times)),
                misses=sum(t > budget for t in times), beyond=sum(t > slack for t in times))


rows = []
all_hashes = {}
for backend in ("native", "wasm"):
    runs, combined = {}, {0: [], 1: []}
    if "--retained" in sys.argv:
        raw = gzip.decompress(Path(f"r26/results/{backend}.txt.gz").read_bytes()).decode()
    else:
        raw = (out / f"{backend}.txt").read_text()
    for line in raw.splitlines():
        burst, r, on, output, trace, extra, *ns = map(int, line.split())
        assert len(ns) == 256 and min(ns) >= 0
        if on:
            assert extra >= ns[-1]
            combined[burst].append(extra)
        else:
            assert extra == 0
        assert (burst, r, on) not in runs
        runs[burst, r, on] = ns
        assert all_hashes.setdefault((burst, 'output'), output) == output
        assert (not on and trace == 0) or (on and trace and all_hashes.setdefault((burst, 'trace'),trace)==trace)
    assert len(runs) == 192
    for b in (0, 1):
        times = [[t for r in range(48) for t in runs[b, r, on]] for on in (0,1)]
        # Diagnostic model. Other work consumes the whole budget except baseline p99.
        slack = p99(times[0])
        delta = [median(runs[b, r, 1])-median(runs[b, r, 0]) for r in range(48)]
        rows.append(dict(runtime=backend, flood=b, jobs=len(times[0]),
                         off=reduce(times[0],slack), on=reduce(times[1],slack),
                         final_with_analysis=reduce(combined[b],slack),
                         paired_us=us(median(delta)), residual_us=us(slack),
                         output=all_hashes[b, 'output'], history=all_hashes[b, 'trace']))
print(json.dumps(rows, indent=2))
