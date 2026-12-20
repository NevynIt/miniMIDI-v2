"""Inject the first installed take at each boundary into an offline timing viewer."""

import csv
import gzip
import json
import struct
from pathlib import Path

here = Path(__file__).resolve().parent
result = here / "results"
build = here.parent / "build-r33"
build.mkdir(exist_ok=True)
data = {}
with (
    (result / "bench.csv").open() as bench,
    gzip.open(result / "timing.bin.gz") as trace,
):
    for row in csv.DictReader(bench):
        n = int(row["slots"])
        raw = trace.read(n * 8)
        mhz, voices = int(row["hz"]) // 1000000, int(row["voices"])
        if row["image"] != "fm33":
            continue
        data.setdefault(
            f"{mhz}-{voices}",
            {
                "timing": list(struct.iter_unpack("<4H", raw[1070 * 8 : 1601 * 8])),
                **{
                    k: int(row[k])
                    for k in ("late", "work", "peakSlot", "slow", "maxLag", "slots")
                },
            },
        )
    if trace.read(1) or len(data) != 15:
        raise ValueError("unexpected evidence")
source = (here / "Voices.src.html").read_text()
(build / "Voices.src.html").write_text(
    source.replace("R33_DATA", json.dumps(data, separators=(",", ":")))
)
