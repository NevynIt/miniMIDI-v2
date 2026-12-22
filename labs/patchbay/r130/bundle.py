"""One offline page with the actual R130 WASM player."""
import base64
import json
from pathlib import Path

here = Path(__file__).resolve().parent
build = here.parent / "build-r130"
fonts = here.parents[1] / "sequencer/web/fonts"


def b64(file):
    return base64.b64encode(file.read_bytes()).decode()


css = ""
notice = (here.parents[2] / "LICENSE").read_text()
notice += "\nR98 stage bank\n" + (build / "labs/mmedia/r98/stage/LICENSE.TXT").read_text()
for name in ("Space", "Plex"):
    css += ("@font-face{font-family:" + name + ";font-weight:100 900;font-display:swap;"
            "src:url(data:font/woff2;base64," + b64(fonts / (name + ".woff2")) + ")}\n")
    notice += "\n" + (fonts / (name + "-LICENSE.txt")).read_text()
css += (here / "style.css").read_text() + (here.parent / "web/sound.css").read_text()
downloads = {name: (here / "results" / f).read_text() for name, f in
             (("takesFile", "takes.csv"), ("trace", "trace.csv"), ("checks", "probe.csv"), ("score", "score.csv"))}
data = dict(binary=b64(build / "reflections.wasm"), downloads=downloads)
js = "'use strict'\n{\n" + "".join(f"const {k} = {json.dumps(v)}\n" for k, v in data.items())
js += (here.parent / "web/sound.js").read_text() + "\n" + (here / "view.js").read_text() + "\n}"
assert "</script" not in js.lower()
html = (here / "index.html").read_text().replace("@@styles@@", css).replace("@@script@@", js)
page = build / "Reflections.html"
page.write_text(html.replace("</head>", "<!--\n" + notice + "-->\n</head>"))
print(page.name, page.stat().st_size, "bytes")
