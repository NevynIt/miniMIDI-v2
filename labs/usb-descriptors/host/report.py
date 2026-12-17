#!/usr/bin/env python3
"""Pack completed bench runs into the static results page data."""

import argparse
import gzip
import hashlib
import json
import shutil
from pathlib import Path

from run import ROOT


def summarize(trace):
    result = []
    prev = None
    for second, row in enumerate(trace):
        if round(row["host"]["elapsed"]) != second:
            raise ValueError(f"Missing observation at second {second}")
        pico = row["pico"]
        if not pico:
            raise ValueError(f"Missing telemetry at second {second}")
        if prev is not None:
            load = []
            for cpu in ["core0", "core1"]:
                a, b = pico[cpu], prev[cpu]
                load.append(round(100 * (a[0] - b[0]) / max(1, a[1] - b[1]), 2))
            result.append(
                {
                    "second": round(row["host"]["elapsed"]),
                    "cpu": load,
                    "rx": pico["rx"],
                    "tx": pico["tx"],
                    "late": pico["late"] - prev["late"],
                    "wrong": row["host"]["wrong"],
                }
            )
        prev = pico
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "build/report")
    args = parser.parse_args()
    build = ROOT / "build"

    def read(name):
        return json.loads((build / (name + ".json")).read_text())

    soak = read("endurance")
    if not soak["host"].get("final") or soak["host"]["elapsed"] < 1800:
        raise ValueError("Incomplete soak")
    trace = (build / "endurance.trace").read_bytes()
    samples = summarize([json.loads(l) for l in trace.splitlines()])
    if len(samples) < 1800:
        raise ValueError("Missing live data")
    checked = read("reconnect")
    loads = read("loads")
    latencies = read("latency")
    fast = read("low-latency")
    _, depth, period, count, *_ = fast["request"]
    latencies.append(
        {
            "depth": depth,
            "period": period,
            "periods": count,
            "ms": fast["alignment_ms"],
            "passed": fast["passed"],
            "detail": fast,
        }
    )
    workload = read("workloads")
    digest = hashlib.sha256((build / "pico/mm_usb.uf2").read_bytes()).hexdigest()
    for entry in [
        soak,
        checked["roundtrip"],
        *[r["detail"] for r in loads + latencies],
        *workload["workloads"].values(),
    ]:
        if entry.get("local_uf2_sha256", digest) != digest:
            raise ValueError("Firmware build changed across runs")
    samples_summary = {
        "longGapSeconds": [x["second"] for x in samples if x["late"]],
        "intervals": len(samples),
        "maxWrong": max(x["wrong"] for x in samples),
        "cpuRange": [
            [min(x["cpu"][i] for x in samples), max(x["cpu"][i] for x in samples)] for i in (0, 1)
        ],
    }
    out = args.out
    out.mkdir(parents=True, exist_ok=True)
    data = dict(
        endurance=soak,
        trace=samples_summary,
        loads=loads,
        latencies=latencies,
        **workload,
        reconnect=checked,
    )
    (out / "results.json").write_text(json.dumps(data, indent=2) + "\n")
    (out / "endurance.jsonl.gz").write_bytes(gzip.compress(trace, mtime=0))
    shutil.copyfile(build / "tones.wav", out / "tones.wav")
    shutil.copyfile(build / "pico/mm_usb.uf2", out / "miniMIDI-rp2040-4x4.uf2")
    print(out, digest)


if __name__ == "__main__":
    main()
