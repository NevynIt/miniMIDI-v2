from pathlib import Path

import json

panel = (
    Path("panel.html")
    .read_text()
    .replace(
        "TRACE284",
        json.dumps(json.loads(Path("report.json").read_text()), separators=(",", ":")),
    )
)
page = Path("../web/index.html")
html = page.read_text()
start = "<!-- FW-G03 -->"
marker = "<!-- FW-P18 -->"
assert html.count(marker) == 1
page.write_text(
    html.split(start if start in html else marker)[0]
    + start
    + "\n"
    + panel
    + marker
    + html.split(marker)[1]
)
