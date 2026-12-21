"""Finite numbered streaming on the R81 fixture. Only an explicit live claim opens a probe."""

import sys
import time
import trial as t
from trial import bench, need, ABC, ROUND, CLAIM, QUALIFY

SESSION = "R81L"
IMAGE = "53769e9ca6dab100fddde0fc50fc60fbc3e4841b620383e508d5402b08f5d717"
OUT = t.OUT / "stream"
t.LAYOUTS.update({4: (2, (5, 4, 4), 10), 5: (1, (5, 4, 4), 13), 6: (0, (6, 4, 4), 0)})
SPLIT = ["SP0803", "SP0903", "SP1003"]
SHARED = [
    "GP1100",
    "GP1101",
    "GP1102",
    "GP1103",
    "SP1204",
    "GP1304",
    "SP1405",
    "GP1505",
    "SP1606",
]


def duration(case):
    if case[0] == "I" or int(case[2:]) < 900:
        return 0
    return 12000 if int(case[2:]) < 1000 else 576000


def wait_stream(case):
    n = duration(case)
    if not n:
        return False
    end = time.monotonic() + n / 48000 + 0.045
    while time.monotonic() < end:
        bench.gate()
        time.sleep(0.01)
    return True


def check_stats(case, phase, stats):
    if phase == 3 and duration(case):
        first = 0xC0000005 + ((int(case[2:]) - 900) << 20)
        expected = duration(case)
        last = first + expected - 1
        if int(case[-1]) >= 7:
            first = (0xB000 + (int(case[2:]) - 900) * 257 + 5) % 65536
            last = (first + expected - 1) % 65536
        for b in ABC:
            v = stats[b]["load"]
            need(
                v["frames"] == v["checked"] == expected
                and v["first"] == first
                and v["last"] == last
                and v["backlog"] < 124
                and not v["errors"]
                and v["f0"] == (1 << 26 if b == "A" else 0)
                and v["f1"] == 0,
                f"{case} {b} incomplete stream {v}",
            )
            need(abs(v["us"] - expected / 0.048) < 1500, f"{case} {b} interval {v}")
    t.check_stats(case, phase, stats)


def phase_result(case, phase, stats, blobs):
    return t.phase_result(
        case, phase, stats, blobs, streaming=bool(phase == 3 and duration(case))
    )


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
