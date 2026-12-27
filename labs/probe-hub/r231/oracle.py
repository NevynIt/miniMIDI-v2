"""Independent integer reference, plus floating DFT cross-check."""

from math import isqrt, pi, cos, sin
from pathlib import Path
import sys

a = [
    int(x.strip("u,"), 16) & 65535
    for x in Path("/mnt/data/Firmware/R208/wave.inc").read_text().split()
]
a = [x - 65536 if x >= 32768 else x for x in a]
assert len(a) == 256


def sample(t, i):
    if t == 0:
        return 32767 if not i else 0
    if t == 3:
        return 32767 if i % 2 else -32768
    if t == 5:
        return -32768
    if t == 4:
        return 0
    phase = i * (2**25) + i * (i - 1) // 2 * 2**21 if t == 1 else i * 2**28
    j = (phase >> 24) % 256
    d = a[(j + 1) % 256] - a[j]
    return a[j] + (d * ((phase >> 9) % 32768) + 16384) // 32768


def bin_power(x, k):
    def project(offset):
        return (
            abs(
                sum(
                    (v * a[(i * k * 2 + offset) % 256] + 16384) // 32768
                    for i, v in enumerate(x)
                )
            )
            // 128
        )

    return project(0) ** 2 + project(64) ** 2


rows = []
for t in range(6):
    x = [sample(t, i) for i in range(128)]
    for j in range(4):
        b = x[32 * j : 32 * j + 32]
        rows.append(
            [
                t,
                j,
                max(map(abs, b)),
                isqrt(sum(v * v for v in b) // 32),
                sum(v in (-32768, 32767) for v in b),
                *b,
            ]
        )
    powers = [bin_power(x, k) for k in range(65)]
    for k, p in enumerate(powers):
        # 0.9 nominal table, Q15 products, then truncate both components.
        ideal = (
            abs(
                sum(
                    v * complex(cos(2 * pi * k * i / 128), -sin(2 * pi * k * i / 128))
                    for i, v in enumerate(x)
                )
            )
            * 0.9
            / 128
        )
        assert abs(p**0.5 - ideal) < 3, (t, k, p, ideal)
    rows.append([t, 4, *powers])
data = "".join(",".join(map(str, row)) + "\n" for row in rows)
if "--create" in sys.argv:
    Path("golden.csv").write_text(data)
assert Path("golden.csv").read_text() == data
