"""One self-contained offline rehearsal. Never request media permissions."""
from pathlib import Path
import base64
import json
import subprocess

here = Path(__file__).resolve().parent
build = here.parent / "build-r117"
fonts = here.parents[1] / "sequencer/web/fonts"


def b64(file):
    return base64.b64encode(file.read_bytes()).decode()


# The four idle envelopes come from the same section of the real tour.
take = subprocess.check_output([build / "native", "1"])
assert len(take) == 16000 * 1216
previews = []
for stem in range(4):
    envelope = []
    for column in range(51):
        start = 6200 + column * 25
        peaks = []
        for k in range(start, start + 25):
            at = k * 1216 + 64 + stem * 192
            peaks.append(max(map(abs, memoryview(take)[at:at+192].cast("h"))))
        envelope.append(max(peaks))
    assert max(envelope) > 0
    previews.append(envelope)

css = ""
notice = (here.parents[2] / "LICENSE").read_text()
notice += "\nNIGHT 8 bank and samples\n" + (build / "labs/mmedia/LICENSE").read_text()
for name in ("Space", "Plex"):
    css += ("@font-face{font-family:" + name + ";font-weight:100 900;font-display:swap;"
            "src:url(data:font/woff2;base64," + b64(fonts / (name + ".woff2")) + ")}\n")
    notice += "\n" + (fonts / (name + "-LICENSE.txt")).read_text()
css += (here / "style.css").read_text() + (here.parent / "web/sound.css").read_text()
downloads = {name: (here / "results" / f).read_text() for name, f in
             (("vectors", "routing.json"), ("trace", "trace.csv"), ("summary", "bars.csv"),
              ("packets", "packets.csv"))}
data = dict(binary=b64(build / "quartet.wasm"), downloads=downloads, previews=previews)
js = "'use strict'\n" + "".join(f"const {k} = {json.dumps(v)}\n" for k,v in data.items())
js += (here.parent / "web/sound.js").read_text()
js += (here / "control.mjs").read_text().replace("export ", "")
js += (here / "view.js").read_text()
assert "</script" not in js.lower()
html = (here / "index.html").read_text().replace("@@styles@@", css).replace("@@script@@", js)
page = build / "Quartet.html"
page.write_text(html.replace("</head>", "<!--\n" + notice + "-->\n</head>"))
print(page.name, page.stat().st_size, "bytes")
