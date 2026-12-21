"""Generate the private-data-free inline timing view from the checked summary."""

import json
from pathlib import Path
import re
from analyze import require

here = Path(__file__).resolve().parent
page = here.parent / "web/index.html"
report = json.loads((here / "results/summary.json").read_text())
data = {"replay": [], "live": []}
for run in report:
    src = run["source"]
    for row in run["trials"]:
        data[src].append(
            {
                k: row[k]
                for k in (
                    "mode",
                    "latency_us",
                    "median_us",
                    "pairs",
                    "attacks",
                    "excluded",
                    "led_messages",
                    "packets",
                    "gaps",
                )
            }
        )
require([t["mode"] for t in data["replay"]] == [0, 1], "Missing replay")
data["liveNote"] = "No paired player trial yet"
data["cpu"] = {
    source: [r["studio"]["core_busy_percent"] for r in report if r["source"] == source]
    for source in data.keys()
    if source in ("replay", "live")
}
data["rejected"] = sum(r["end"]["excluded"] for r in report if r["source"] == "replay")
text, n = re.subn(
    r'(<script type="application/json" id="r45-data">).*?(</script>)',
    lambda m: m[1] + json.dumps(data, separators=(",", ":")) + m[2],
    page.read_text(),
    flags=re.S,
)
require(n == 1, "Missing timing panel")
page.write_text(text)
