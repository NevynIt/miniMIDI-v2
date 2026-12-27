import base64, sys
from pathlib import Path

panel = (
    Path("panel.html")
    .read_text()
    .replace("WASM218", base64.b64encode(Path(sys.argv[1]).read_bytes()).decode())
    .replace("ACTIONS218", ",".join(Path("actions.txt").read_text().split()))
)
page = Path("../web/index.html")
html = page.read_text()
start = "<!-- FW-E07 -->"
marker = "<!-- FW-Q01 -->"
assert html.count(marker) == 1
page.write_text(
    html.split(start if start in html else marker)[0]
    + start
    + "\n"
    + panel
    + marker
    + html.split(marker)[1]
)
