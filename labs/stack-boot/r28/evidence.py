"""Read only pinned Git objects. Do not import code from sibling worktrees."""
import csv
import gzip
import io
import struct
import subprocess
from collections import defaultdict

R13 = "f1aa73505295a815436646d984c4819c3e097135:labs/object-store/r13/"
R16 = "5d5c7c4d0dad1c917197f83af5aed3f27313730b:labs/dsp-vm/r16/results/"
# UTC, mode, voice count, peak microseconds, rolling PCM hash
TAKES = {
    "A": ("095335.518983", 2, 30, 654, "f48792b7"),
    "B": ("095514.097478", 2, 24, 525, "ad53e0bd"),
    "C": ("095340.567249", 4, 30, 509, "f48792b7"),
}


def read(path):
    return subprocess.check_output(["git", "show", path])


def rows(path):
    return csv.DictReader(io.StringIO(read(path).decode()))


def jobs():
    data = gzip.decompress(read(R16 + "timing.bin.gz"))
    cursor = 0
    traces = {}
    for row in rows(R16 + "bench.csv"):
        n = int(row["slots"])
        block = data[cursor:cursor + n * 8]
        cursor += n * 8
        for board, (utc, mode, voices, peak, digest) in TAKES.items():
            if row["time"] != "20261220T" + utc + "Z":
                continue
            assert row["end"] == "complete" and row["hash"] == digest
            assert [int(row[k]) for k in ("hz", "bus", "mode", "voices", "late")] == [
                150000000, 3, mode, voices, 0]
            samples = list(struct.iter_unpack("<4H", block))
            assert len(samples) == n == 3300
            assert sum(s[0] for s in samples) == int(row["total"])
            assert max(s[0] for s in samples) == int(row["work"]) == peak
            traces[board] = [work + lag for work, lag, _, _ in samples]
            assert max(traces[board]) == int(row["worst"]) == peak
            assert int(row["heap"]) == 25000
    assert cursor == len(data) and traces.keys() == TAKES.keys()
    link = next(rows(R16 + "footprint.csv"))
    assert link["build"] == "measured"
    assert (int(link["loadBytes"]), int(link["xipBytes"])) == (119012, 6320)
    return dict(sorted(traces.items())), int(link["staticSpan"]) + 25000 + int(link["reservedStack"])


def storage():
    # R13 round-robin policy, in millionths of a byte to avoid rounding drift.
    durations = defaultdict(list)
    for row in rows(R13 + "trace.csv"):
        if row["streams"] == "8":
            seq = durations[row["source"]]
            assert int(row["request"]) == len(seq)
            seq.append(int(row["us"]))
    summaries = {}
    for src, seq in durations.items():
        assert len(seq) == 1024
        capacity = 8192 * 10**6
        page = capacity // 4
        rate = 48000 * 4
        fill = [capacity] * 8
        minimum = capacity
        for i, us in enumerate(seq):
            slot = i % 8
            wait = max(0, (fill[slot] + page - capacity + rate - 1) // rate)
            fill = [level - (us + wait) * rate for level in fill]
            minimum = min(minimum, *fill)
            fill[slot] += page
        ref = next(r for r in rows(R13 + "buffers.csv") if r["source"] == src
                   and [r[k] for k in ("streams", "bytes_per_frame", "pitch", "KiB_each")]
                   == ["8", "4", "1", "8"])
        assert minimum // 10**6 == int(ref["min_B"]) and minimum > 0
        summaries[src] = (max(seq), minimum // 10**6, len(seq)*page//sum(seq))
    assert set(summaries) == {"sf2", "wav"}
    return summaries
