import base64, sys
from pathlib import Path

panel = (
    Path("panel.html")
    .read_text()
    .replace("METER_WASM", base64.b64encode(Path(sys.argv[1]).read_bytes()).decode())
)
page = Path("../web/index.html")
html = page.read_text()
start = "<!-- FW-P18 -->"
marker = "<!-- FW-I07 -->"
assert html.count(marker) == 1
page.write_text(
    html.split(start if start in html else marker)[0]
    + start
    + "\n"
    + panel
    + marker
    + html.split(marker)[1]
)
