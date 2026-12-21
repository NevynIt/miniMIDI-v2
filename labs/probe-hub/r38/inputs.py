"""Extract a bounded set of adjacent physical test frames from the R37 replay."""

import csv
import struct
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / "build/r38"
sys.path.insert(0, str(OUT / "upstream/r37"))
import replay as r

sys.path.pop(0)


def frames():
    # Precede each epoch with the final frame of the previous epoch.
    # An unscored primer lets all three DMA samplers see the first FS.
    yield 0
    for start in starts():
        if start:
            yield start - 1
        yield start
        yield start + 1
        yield start + 2


def starts():
    return sorted(
        [int(row["start_frame"]) for row in csv.DictReader((r.DATA / "maps.csv").open())]
        + [k * 32 for k in (1400, 1610, 1620)]
    )


def emit():
    r.verify()
    data = r.reference()
    rows = list(r.trace())
    # The uncalled R37 renderer's score is deliberately absent.
    (OUT / "changes.inc").write_text("{}\n")
    with (OUT / "fixture.inc").open("w") as f:
        print("constexpr Frame frames[] = {", file=f)
        for n in frames():
            values = struct.unpack_from("<16H", data, n * 32)
            row = rows[n // 32]
            print("{%d,%d,{%s}}," % (n, int(row["epoch"]), ",".join(map(str, values))), file=f)
        print("};\nconstexpr Offer offers[] = {", file=f)
        for k, row in enumerate(rows):
            if row["decision"] != "-":
                words = struct.unpack_from("<512H", data, k * 1024)[::16]
                print("{%d,{%s}}," % (k, ",".join(map(str, words))), file=f)
        print("};", file=f)


if __name__ == "__main__":
    emit()
