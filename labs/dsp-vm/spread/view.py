"""Publish the four comparisons without including the device session log."""

import csv
import io
import json
from base64 import b64encode
from pathlib import Path

here = Path(__file__).resolve().parent
trials = {}
with (here / "results/bench.csv").open() as f:
    for row in csv.DictReader(f):
        if row["check"] == "fixed":
            key = (int(row["mode"]), int(row["width"]), row["board"])
            trials[key] = max(trials.get(key, 0), int(row["work"]))

table = io.StringIO()
writer = csv.writer(table)
writer.writerow(["voices", "mode", "A_peak_us", "B_peak_us", "C_peak_us"])
peaks = []
for split, width in [(0, 6), (1, 6), (1, 12), (1, 16)]:
    sample = [trials[split, width, board] for board in "ABC"]
    writer.writerow([3 * width, "split" if split else "solo", *sample])
    peaks.append(sample)

out = here.parent / "build-spread"
out.mkdir(exist_ok=True)
source = (here / "Spread.src.html").read_text()
(out / "Spread.html").write_text(
    source.replace("R22_PEAKS", json.dumps(peaks)).replace(
        "R22_CSV", b64encode(table.getvalue().encode()).decode()
    )
)
