"""Inject measured, verified rows into the standalone timing page."""

import csv
import json
from pathlib import Path

here = Path(__file__).resolve().parent


def read(name):
    with (here / "results" / (name + ".csv")).open() as f:
        return list(csv.DictReader(f))


data = {
    "limits": read("limits"),
    "matrix": [r for r in read("matrix") if r["engine"] == "pair"],
    "memory": read("psram"),
}
source = (here / "Comparison.src.html").read_text()
out = here.parent / "build-r16"
out.mkdir(exist_ok=True)
(out / "Comparison.src.html").write_text(
    source.replace("R16_DATA", json.dumps(data, separators=(",", ":")))
)
