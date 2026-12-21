"""One standalone page with a deterministic digital sink and opt-in browser preview."""
import base64
import json
from pathlib import Path

here = Path(__file__).resolve().parent
build = here.parent / "build-r87"
fonts = here.parents[1] / "sequencer/web/fonts"


def encoded(file):
    return base64.b64encode(file.read_bytes()).decode()


css = ""
notice = (here.parents[2] / "LICENSE").read_text()
for file in ("usb-descriptors/usb-host/GRIDPICO-LICENSE", "usb-descriptors/ensemble/dsp-vm/NOTICE.md"):
    notice += "\n" + (build / file).read_text()
for name in ("Space", "Plex"):
    css += ("@font-face{font-family:" + name + ";font-weight:100 900;font-display:swap;"
            "src:url(data:font/woff2;base64," + encoded(fonts / (name + ".woff2")) + ")}\n")
    notice += "\n" + (fonts / (name + "-LICENSE.txt")).read_text()
css += (here / "style.css").read_text()
css += (here.parent / "web/sound.css").read_text()
data = dict(binary=encoded(build / "stock.wasm"), recipe=(here / "replay.json").read_text(),
            evidence=(here / "results/summary.csv").read_text())
js = "'use strict'\n" + "".join(f"const {k} = {json.dumps(v)}\n" for k,v in data.items())
js += (here.parent / "web/sound.js").read_text()
js += (here / "view.js").read_text()
assert "</script" not in js.lower()
html = (here / "index.html").read_text().replace("@@styles@@", css).replace("@@script@@", js)
page = build / "FirstKeys.html"
page.write_text(html.replace("</head>", "<!--\n" + notice + "-->\n</head>"))
print(page, page.stat().st_size, "bytes")
