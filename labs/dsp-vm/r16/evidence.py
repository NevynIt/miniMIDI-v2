"""One independent direct render per requested voice count. No device I/O."""

import hashlib
import struct
import subprocess
from functools import lru_cache
from pathlib import Path

BUILD = Path(__file__).resolve().parents[1] / "build-r16"


@lru_cache(maxsize=48)
def reference(v):
    ref = subprocess.check_output([BUILD / "reference", str(v)])
    assert len(ref) == 3300 * 64 and not any(ref[: 600 * 64])
    return ref


def proof(row, timings, pcm=None):
    v, n = int(row["requested"]), int(row["slots"])
    assert 1 <= v <= 48 and 600 < n <= 3300 and int(row["width"]) == (v + 2) // 3
    assert row["end"] == ("complete" if n == 3300 else "overrun")
    assert abs(int(row["khz"]) * 1000 - int(row["hz"])) < 250000
    assert int(row["stack"]) < 7800 and int(row["setup"]) < 7800
    assert 0 <= int(row["hits"]) <= int(row["accesses"])
    for bit, label in enumerate(("sramWords", "flashWords")):
        assert (int(row[label]) > 0) == bool(int(row["bus"]) & (1 << bit))
    if n == 3300:
        assert int(row["voices"]) == v and row["active"] == "0"
    ref = reference(v)[: n * 64]
    digest = 2166136261
    first = peak = 0
    for i, (x,) in enumerate(struct.iter_unpack("<h", ref)):
        digest = ((digest ^ (x & 65535)) * 16777619) & 0xFFFFFFFF
        if not first and x:
            first = i
        peak = max(peak, abs(x))
    assert f"{digest:08x}" == row["hash"] and int(row["first"]) == first
    assert int(row["peak"]) == peak and int(row["clips"]) == 0
    tail = ref[600 * 64 :]
    if pcm is not None:
        if pcm != tail:
            raise RuntimeError("actual capture differs from reference")
    else:
        assert row["sha256"] == hashlib.sha256(tail).hexdigest()
    blocks = list(struct.iter_unpack("<HHHH", timings))
    work, lag, synth, mixer = zip(*blocks)
    assert len(blocks) == n and min(work) > 0
    for k, value in {
        "work": max(work),
        "worst": max(x + y for x, y in zip(work, lag)),
        "total": sum(work),
        "slow": sum(x > 666 for x in work),
        "synth": max(synth),
        "render": sum(synth),
        "mix": max(mixer),
        "mixing": sum(mixer),
    }.items():
        assert int(row[k]) == value, k
    return {
        "sha256": hashlib.sha256(tail if pcm is None else pcm).hexdigest(),
        "samples": len(tail) // 2,
        "p99": sorted(work)[(99 * n - 1) // 100],
        "peakSlot": work.index(max(work)),
        "maxLag": max(lag),
        "firstSlow": next((k for k, x in enumerate(work) if x > 666), -1),
    }
