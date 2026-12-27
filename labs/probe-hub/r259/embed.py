import base64, sys
from pathlib import Path

panel = (
    Path("panel.html")
    .read_text()
    .replace("HAT_BYTES", base64.b64encode(Path(sys.argv[1]).read_bytes()).decode())
)
panel = panel.replace("HAT_ACTIONS", ",".join(Path("actions.txt").read_text().split()))
page = Path("../web/index.html")
html = page.read_text()
start = "<!-- FW-I07 -->"
marker = "<!-- FW-I08 -->"
assert html.count(marker) == 1
page.write_text(
    html.split(start if start in html else marker)[0]
    + start
    + "\n"
    + panel
    + marker
    + html.split(marker)[1]
)
