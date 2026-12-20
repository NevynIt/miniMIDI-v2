"""Bundle the same Emscripten module used by Node into one local HTML file."""

import csv
import json
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
b = here.parent / "build-r27"
fields = [s[6:-1] for s in (here / "trace.inc").read_text().splitlines()]
web = "--web" in sys.argv
with (here / "results/patches.csv").open() as f:
    edits = [
        [int(v) for v in values] for name, *values in csv.reader(f) if name == "repatch"
    ]
if len(edits) != 6 or edits[0][0] != 0:
    raise ValueError("Expected initial mapping and five edits")
ui = (
    (here / "ui.js")
    .read_text()
    .replace("__FIELDS__", json.dumps(fields))
    .replace("__EDITS__", json.dumps(edits))
)
if web:
    ui += "\n" + (here / "listen.js").read_text()
core = (b / "music.js").read_text()
assert "</script" not in core.lower() and "</script" not in ui.lower()
page = (here / "page.html").read_text().replace("/*UI*/", ui).replace("/*WASM*/", core)
if web:
    page = page.replace(
        '<span class="lab">/ &nbsp; DSP Lab</span>',
        '<a href="demos.html" class="tiny">All demos</a>',
    ).replace("OFFLINE &nbsp;·&nbsp; ", "")
    page = page.replace(
        "Silent visual playback &nbsp;·&nbsp; No device access or network required",
        "Listen plays the rendered WAV locally &nbsp;·&nbsp; Edits stop playback",
    )
notice = (here.parent / "NOTICE.md").read_text()
license_text = (here.parents[2] / "LICENSE").read_text()
target = b / ("undertow.web.html" if web else "Undertow.html")
target.write_text(page + "\n<!--\n" + notice + license_text + "\n-->\n")
