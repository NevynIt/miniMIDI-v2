"""Insert measured control traces into an offline Visual Explainer figure."""

import csv
import json
from pathlib import Path

here = Path(__file__).parent
build = here.parent / "build-r05"
data = {}


def rows(table):
    with (build / "native" / (table + ".csv")).open() as f:
        yield from csv.DictReader(f)


for row in rows("trace"):
    name = row["run"] + row["board"]
    if name in ("straightA", "takeoverA", "takeoverB", "lossB", "jumpA"):
        data.setdefault(name, []).append(
            [int(row[k]) for k in ("frame", "colour", "feedback", "pan")]
            + [row["input"]]
        )
for row in rows("zoom"):
    data.setdefault(row["width"], []).append(
        [int(row[k]) for k in ("frame", "cell", "step", "linear")]
    )
data["pulse"] = [
    list(map(int, row.values())) for row in rows("lfo") if int(row["frame"]) < 96
]
source = (here / "Sweep.src.html").read_text()
(build / "Sweep.src.html").write_text(
    source.replace("R05_DATA", json.dumps(data, separators=(",", ":")))
)
