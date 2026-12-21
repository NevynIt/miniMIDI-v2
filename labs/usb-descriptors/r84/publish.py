"""Embed only measured peaks and disconnect markers on the public page."""

import array
import json
from pathlib import Path
import re
import sys

from analyze import inspect, settings

lab = Path(__file__).resolve().parents[1]
p = Path(sys.argv[1])
run = inspect(p)
run["settings"] = settings(p)
dest = lab / "r84/results"
assert run["timing"] and run["timing"]["blocks"] == run["played"] // 48
dest.mkdir(exist_ok=True)
(dest / "summary.json").write_text(json.dumps(run, indent=2) + "\n")
(dest / "events.jsonl").write_bytes((p / "events.jsonl").read_bytes())

offset = run["leading"] * 4
frames = run["played"]
samples = array.array(
    "h", (p / "return.s16").read_bytes()[offset : offset + 4 * frames]
)
if sys.byteorder != "little":
    samples.byteswap()
# 240 equal bins of the stereo digital return. No resampling or edits.
peaks = [
    max(map(abs, samples[2 * (i * frames // 240) : 2 * ((i + 1) * frames // 240)]))
    for i in range(240)
]
data = {key: run[key] for key in ("played", "mismatch", "windows", "timing")}
data["peaks"] = peaks
index = lab / "web/index.html"
html, n = re.subn(
    '(<script type="application/json" id="s84-data">).*?(</script>)',
    lambda m: m[1] + json.dumps(data, separators=(",", ":")) + m[2],
    index.read_text(),
)
assert n == 1
index.write_text(html)
