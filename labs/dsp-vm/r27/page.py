"""Bundle the same Emscripten module used by Node into one local HTML file."""

import json
from pathlib import Path

here = Path(__file__).resolve().parent
b = here.parent / "build-r27"
fields = [s[6:-1] for s in (here / "trace.inc").read_text().splitlines()]
runs = json.loads((b / "runs.json").read_text())
demo = next(r for r in runs if r["name"] == "repatch")
ui = (
    (here / "ui.js")
    .read_text()
    .replace("__FIELDS__", json.dumps(fields))
    .replace("__EDITS__", json.dumps(demo["edits"]))
)
core = (b / "music.js").read_text()
assert "</script" not in core.lower() and "</script" not in ui.lower()
page = (here / "page.html").read_text().replace("/*UI*/", ui).replace("/*WASM*/", core)
notice = (here.parent / "NOTICE.md").read_text()
license_text = (here.parents[2] / "LICENSE").read_text()
(b / "Undertow.html").write_text(page + "\n<!--\n" + notice + license_text + "\n-->\n")
