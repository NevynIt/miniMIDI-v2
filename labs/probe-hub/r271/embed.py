import json
from pathlib import Path

d = Path(__file__).resolve().parent
trace = [json.loads((d / f"p{i}.json").read_text()) for i in (2, 4)]
page = d.parent / "web/index.html"
html = page.read_text()
marker = "<!-- FW-HAL-CONTROL -->"
start = "<!-- FW-Q01 -->"
chunk = (
    (d / "panel.html")
    .read_text()
    .replace("TRACE_DATA", json.dumps(trace, separators=(",", ":")))
)
assert html.count(marker) == 1
page.write_text(
    html.split(start if start in html else marker)[0]
    + start
    + "\n"
    + chunk
    + marker
    + html.split(marker)[1]
)
