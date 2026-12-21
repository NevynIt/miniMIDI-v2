"""Bundle the disk companion, independent of the hosted WebAssembly build."""

import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from sound import with_sound

src = Path("tide/standalone.html").read_text()
script = Path("tide/serial.js").read_text()
page = Path("ensemble/page.html").read_text()
score = Path("ensemble/show.lua").read_text().strip()
assert score in page
roots, tune = re.findall(r"ipairs\{([^}]+)\}", score)
step = int(re.search(r"local step = (\d+)", score)[1])
notes = {
    "roots": list(map(int, roots.split(","))),
    "tune": [int(k) if k != "t" else None for k in tune.split(",")],
    "step": step / 1000,
}
src = src.replace("<!--PAGE-->", page)
src = src.replace("/*SCRIPT*/", script.replace("/*score*/{}", json.dumps(notes)))
Path("build-tide/START.HTM").write_text(with_sound(src))
