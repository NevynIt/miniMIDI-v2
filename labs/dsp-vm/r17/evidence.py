"""Validate measured timing, sample digests, source identity and both link maps."""

import csv
import gzip
import hashlib
import io
import json
import struct
import subprocess
import sys
from pathlib import Path

b = Path("build-r17")
dest = b / "results"
old = Path("r17/results")
dest.mkdir(exist_ok=True)
record = sys.argv[1:] == ["--collect"]
files = sorted((b / "takes").glob("*.json"))
if record:
    rows = [json.loads(path.read_text()) for path in files]
    timing = b"".join(path.with_suffix(".bin").read_bytes() for path in files)
    (dest / "timing.bin.gz").write_bytes(gzip.compress(timing, mtime=0))
    with (dest / "bench.csv").open("w") as f:
        out = csv.DictWriter(
            f,
            fieldnames=["time"] + [k for k in rows[0] if k != "time"],
            lineterminator="\n",
        )
        out.writeheader()
        out.writerows(rows)
else:
    rows = list(csv.DictReader((old / "bench.csv").open()))
    timing = gzip.decompress((old / "timing.bin.gz").read_bytes())
assert len(rows) == 29


def number(r, k):
    return int(r[k])


def voices(r):
    return number(r, "width") * 3


def find(n, mode=5):
    return next(r for r in rows if voices(r) == n and number(r, "mode") == mode)


offset = 0
for row in rows:
    n, k, mode = voices(row), number(row, "slots"), number(row, "mode")
    jobs = list(struct.iter_unpack("<5H", timing[offset : offset + 10 * k]))
    offset += 10 * k
    timer = sorted(j[0] for j in jobs)
    assert (k == 3300) == (row["end"] == "complete")
    assert number(row, "khz") == 150000 and number(row, "hz") == 150000000
    assert (
        number(row, "work") == max(timer)
        and number(row, "p99") == timer[(k * 99 - 1) // 100]
    )
    assert number(row, "synth") == max(j[2] for j in jobs)
    assert sum(timer) == number(row, "total") and number(row, "slow") == sum(
        t > 666 for t in timer
    )
    assert number(row, "render") == sum(j[2] for j in jobs)
    assert number(row, "stack") < 8192 and number(row, "loader") == 2072
    assert number(row, "differences") == 0 and number(row, "samples") == 32 * (k - 600)
    assert number(row, "refused") == {7: 1, 8: 6}.get(mode, 0)
    cues = [x for x in (1200, 1410, 1900, 2520) if x < k and mode in (5, 6)]
    assert number(row, "changes") == len(cues)
    if cues:
        assert number(row, "start") == cues[0] and number(row, "last") == cues[-1]
    expected_b = mode in (1, 3) or len(cues) % 2
    assert row["fn"] == ("2007d801" if expected_b else "2007d001")
    pcm = subprocess.check_output([b / "host", str(n), str(mode)])
    if mode not in (4, 5):
        ref = subprocess.check_output(["build-r16/reference", str(n)])
        assert pcm == ref
    assert len(pcm) == 3300 * 64 and not any(pcm[: 600 * 64])
    assert hashlib.sha256(pcm[600 * 64 : k * 64]).hexdigest() == row["sha256"]
    h = 2166136261
    for (v,) in struct.iter_unpack("<H", pcm[: k * 64]):
        h = ((h ^ v) * 16777619) & 0xFFFFFFFF
    assert f"{h:08x}" == row["hash"]
assert offset == len(timing)
print(
    len(rows),
    "takes",
    offset // 10,
    "jobs",
    sum(number(r, "samples") for r in rows),
    "compared PCM samples",
)
r16 = next(
    r
    for r in csv.DictReader(Path("r16/results/bench.csv").read_text().splitlines())
    if r["time"] == "20261220T095045.684529Z"
)
assert (
    r16["hash"] == find(30, 0)["hash"] == "f48792b7"
    and r16["sha256"] == find(30, 0)["sha256"]
)
# R13 timed 2KiB reads only. A conservative model charges the measured R17
# guest stage in full after one page has arrived, with a 32-frame quantizer.
trace = subprocess.check_output(
    ["git", "show", "f1aa73505295:labs/object-store/r13/trace.csv"], text=True
)
latencies = [int(row["us"]) for row in csv.DictReader(io.StringIO(trace))]
assert len(latencies) == 10240 and max(latencies) == 7037
overhead = max(number(r, "stage") for r in rows)
assert overhead == 122
with (dest / "readiness.csv").open("w") as f:
    print("leadBlocks,leadUsFloor,ready,skipped,servicePlusStageMaxUs", file=f)
    for lead in range(1, 13):
        ready = sum((us + overhead) * 3 <= 2000 * lead for us in latencies)
        print(
            lead,
            lead * 2000 // 3,
            ready,
            len(latencies) - ready,
            max(latencies) + overhead,
            sep=",",
            file=f,
        )
    assert ready == 10240


# Physical test and the integrated Studio link at the same slot addresses.
def symbols(text):
    return {
        f[2]: int(f[0], 16) for f in map(str.split, text.splitlines()) if len(f) == 3
    }


nm = symbols((b / "native-pico2.nm").read_text())
trial = symbols(
    subprocess.check_output(["arm-none-eabi-nm", b / "trial.elf"], text=True)
)
for image in [nm, trial]:
    assert image["__HeapLimit"] == image["__StackLimit"] == 0x2007D000
    assert (
        image["__end__"] < image["__HeapLimit"] and image["__StackBottom"] >= 0x2007E000
    )
    assert image["_ZN3r174bankE"] < image["__end__"]
assert any("nativeCommand" in key for key in nm) and "mm_r18_control" in nm
assert "_ZN3r174cardE" in nm and nm["_ZN3r174cardE"] < 0x11000000
with (dest / "unified.csv").open("w") as f:
    print("flashSpan,staticSRAM,slots,heapSpan,stackBottom", file=f)
    print(
        nm["__flash_binary_end"] - 0x10000000,
        nm["__end__"] - 0x20000000,
        4096,
        nm["__HeapLimit"] - nm["__end__"],
        hex(nm["__StackBottom"]),
        sep=",",
        file=f,
    )
# Sensitivity only, not a simultaneous hardware run. Apply the earlier observed
# static kernel's DMA peak difference to the measured 30-voice swap peak.
bus = next(
    r
    for r in csv.DictReader(Path("r16/results/bench.csv").read_text().splitlines())
    if r["time"] == "20261220T095340.567249Z"
)
dma = number(bus, "work") - number(r16, "work")
assert dma == 1 and number(bus, "bus") == 3
with (dest / "model.csv").open("w") as f:
    print(
        "extraCacheMBps,cacheUs,dmaDeltaUs,modeledJobUs,marginUs,skippedAt12Blocks",
        file=f,
    )
    for speed in [0, 10, 20, 40]:
        cost = 2048 / speed if speed else 0
        peak = number(find(30), "work") + cost + dma
        skipped = sum(us + overhead + cost + dma > 8000 for us in latencies)
        print(
            speed, cost, dma, peak, round(2000 / 3 - peak, 1), skipped, sep=",", file=f
        )
if not record:
    for name in (
        "modules.csv",
        "readiness.csv",
        "unified.csv",
        "covers.txt",
        "model.csv",
    ):
        assert (dest / name).read_bytes() == (old / name).read_bytes(), name
print("R16 match, R13 scheduling, target rejection, cues, captures, maps passed")
