"""Decode grouped slots independently from the C++ encoder. Offline by default."""

import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/r81"
sys.path.insert(0, str(ROOT / "r39"))
sys.path.insert(0, str(ROOT))
from r39 import bench
import judge
from judge import ABC, stamp, need

ROUND = "R81"
CLAIM = "37ff9e0a4825"
IMAGE = "7327bdcdb86d25d198e81e353bbc3c747aea9c8f6a6a8a00e66345e9440c582d"
SPLIT = [
    "SP0100",
    "SP0101",
    "SP0102",
    "SP0103",
    "SN0113",
    "SL0123",
    "SX0133",
    "SV0143",
    "SP0153",
]
SHARED = [f"GP{n+i:04}" for n in (200, 210, 220) for i in range(4)] + [
    "GN0233",
    "GV0243",
    "GP0253",
]
QUALIFY = bench.QUALIFY

# Tuple of guard, channel counts in order, and residual bits at the end of the last turn.
LAYOUTS = {
    0: (32, (4, 2, 2), 0),
    1: (16, (3, 4, 4), 0),
    2: (8, (4, 4, 4), 8),
    3: (4, (5, 4, 4), 4),
}


def layout(case):
    return LAYOUTS[int(case[-1])]


def tag(case):
    if case[0] == "I":
        return None
    gap, (a, b, c), tail = layout(case)
    return int.from_bytes(
        bytes([0x82 if int(case[-1]) >= 7 else 0x81, gap, 16 * a + b, tail]), "big"
    )


def check_stats(case, phase, stats):
    need(sorted(stats) == list(ABC), "all participants required")
    bench.check_stats(case, phase, stats, tag(case))
    if case[0] == "I":
        return
    if phase == 3 and case[1] in "LX":
        for b in ABC:
            expected = (0x8000 if b == "A" else 0x8007) if case[1] == "X" else 2
            need(stats[b]["got"] == expected, f"unexpected fault at {b} {stats[b]}")
    if phase == 3 and case[1] == "P":
        need(all(not v["tx"] for v in stats.values()), "unsent queue")


def pattern(n, f, b, ch):
    if f < 4:
        return 65535 if f >= 2 else 0
    if f < 8:
        return 0xAAAA if (b == "B") ^ (f >= 6) else 0x5555
    return stamp((n * 4096) | (f * 256) | (ABC.index(b) * 16 + ch)) & 65535


def fields(case, f, streaming=False):
    """Occupied fields as (offset in frame, width, owner, value)."""
    n = int(case[2:])
    gap, counts, tail = layout(case)
    compact = streaming and n % 10 >= 7
    width = 16 if compact else 32
    number = 0xD3000000 + n * 256 + 5 + f
    if compact:
        number = (0xB000 + (n - 900) * 257 + f + 5) % 65536
    elif streaming:
        number = 0xC0000000 + (n - 900) * 1048576 + f + 5
    yield 0, width, "A", number ^ (0x04000000 if case[1] == "X" and f == 2 else 0)
    if case[1] == "N" or (case[1] == "X" and f >= 2):
        return
    pos = width
    order = "ACB" if (n // 10 + (0 if compact else f)) % 2 else "ABC"
    for j, b in enumerate(order):
        present = not (b == "B" and case[1] in "VL")
        for ch in range(counts[j]):
            if present:
                yield pos, 16, b, pattern(n, f + 8 if streaming else f, b, ch)
            pos += 16
        if j == 2 and tail:
            if present:
                yield pos, tail, b, (1 << tail) - 1 if f % 4 >= 2 else 0
            pos += tail
        pos += gap
    need(pos == 256, "frame length")


def score(case, signals, lanes, streaming=False):
    report = []
    for f in range(12):
        start = f * 256
        owners = "".join(
            next((b for b in ABC if signals[b][i]), "-")
            for i in range(start, start + 256)
        )
        want = ["-"] * 256
        parts = list(fields(case, f, streaming))
        for off, width, b, value in parts:
            want[off : off + width] = [b] * width
        need(
            owners == "".join(want),
            f"{case} frame {f} direction errors {[j for j in range(256) if owners[j]!=want[j]][:20]}",
        )
        row = []
        for off, width, b, value in parts:
            rx = []
            for receiver in ABC:
                seq = lanes[receiver][b if case[0] == "S" else "A"]
                actual = int(seq[start + off : start + off + width], 2)
                need(
                    actual == value,
                    f"{case} frame {f} bit {off} {b} to {receiver} expected {value:x} saw {actual:x}",
                )
                rx.append(actual)
            row.append([off, width, b, *rx])
        report.append(row)
    return report


def phase_result(case, phase, stats, blobs, streaming=False):
    if phase != 3:
        return judge.phase_result(case, phase, stats, blobs, tag(case))
    signals, lanes, boards = {}, {}, {}
    for b in ABC:
        localbuf, wire = judge.validate(b, blobs[b], stats[b], 3072)
        pin = 4 + ABC.index(b) if case[0] == "S" else 4
        signals[b], boards[b] = judge.local(
            localbuf, pin, 3072, False, prefix=streaming
        )
        lanes[b] = {
            c: "".join(format(w, "032b") for w in judge.read(wire, ABC.index(c)))
            for c in (ABC if case[0] == "S" else "A")
        }
    need(
        not any(sum(column) > 1 for column in zip(*signals.values())),
        f"{case} multiple enables",
    )
    return dict(bits=3072, boards=boards, frames=score(case, signals, lanes, streaming))


if __name__ == "__main__":
    spec = sys.modules[__name__]
    if (
        len(sys.argv) == 4
        and sys.argv[1:3] == ["--assigned", CLAIM]
        and sys.argv[3] in ("split", "isolated", "bounded")
    ):
        bench.main(sys.argv[3], spec)
    else:
        print("Offline", bench.image(spec)[2], SPLIT, QUALIFY, SHARED)
