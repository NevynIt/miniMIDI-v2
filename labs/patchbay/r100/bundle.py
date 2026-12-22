"""One offline page with the actual R100 WASM player and native score preview."""
import base64
import json
from pathlib import Path

here = Path(__file__).resolve().parent
build = here.parent / "build-r100"
fonts = here.parents[1] / "sequencer/web/fonts"


def b64(file):
    return base64.b64encode(file.read_bytes()).decode()


css = ""
notice = (here.parents[2] / "LICENSE").read_text()
notice += "\nAPC Live sample bank\n" + (build / "labs/apc-emulator/r101/r99/LICENSE.TXT").read_text()
for name in ("Space", "Plex"):
    css += ("@font-face{font-family:" + name + ";font-weight:100 900;font-display:swap;"
            "src:url(data:font/woff2;base64," + b64(fonts / (name + ".woff2")) + ")}\n")
    notice += "\n" + (fonts / (name + "-LICENSE.txt")).read_text()
css += (here / "style.css").read_text() + (here.parent / "web/sound.css").read_text()
downloads = {name: (here / "results" / f).read_text() for name, f in
             (("events", "events.csv"), ("tests", "sessions.csv"), ("digests", "takes.csv"))}
data = dict(binary=b64(build / "score.wasm"), downloads=downloads,
            rolls=json.loads((build / "rolls.json").read_text()))
js = "'use strict'\n{\n" + "".join(f"const {k} = {json.dumps(v)}\n" for k, v in data.items())
js += (here.parent / "web/sound.js").read_text() + "\n" + (here / "view.js").read_text() + "\n}"
assert "</script" not in js.lower()
html = (here / "index.html").read_text().replace("@@styles@@", css).replace("@@script@@", js)
page = build / "Still-playing.html"
page.write_text(html.replace("</head>", "<!--\n" + notice + "-->\n</head>"))
print(page.name, page.stat().st_size, "bytes")
