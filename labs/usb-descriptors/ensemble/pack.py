"""Generate the board rack and Harmony insert with the same VM as the board."""

import shutil
import subprocess
from pathlib import Path

out = Path("build/ensemble")
out.mkdir(exist_ok=True)
vm = Path("ensemble/dsp-vm")
src = (vm / "examples/harmony.rack").read_text()
harmony = src.split("@part Harmony - mute\n")[1].split("@part Chimes")[0]
(out / "HARMONY.DSP").write_text(harmony)
duet = Path("engine/duet")
rack = (duet / "duet.rack").read_text().split("; One mono send")[0]
rack = rack.replace("Reed 2 b4", "Reed 3 b4").replace("notes b4 6", "notes b4 9")
(out / "BAND.TXT").write_text(rack)
for verb, name in (("pack", "BAND.TXT"), ("assemble", "HARMONY.DSP")):
    binary = out / (name + ".bin")
    subprocess.run(["build/ensemble-pack/cli", verb, out / name, binary], check=True)
    (out / (name + ".inc")).write_text(",".join(map(str, binary.read_bytes())) + "\n")
shutil.copyfile("artifacts/apc.html", out / "APC.HTM")
shutil.copyfile("artifacts/APC-keys.pdf", out / "KNOBS.PDF")
(out / "NOTICE.TXT").write_text(
    Path("../../LICENSE").read_text()
    + (vm / "NOTICE.md").read_text()
    + Path("artifacts/NOTICES.txt").read_text()
)
here = Path("ensemble")
for name in ["BUILD.JS", "SHOW.LUA"]:
    shutil.copyfile(here / "pages" / name, out / name)
entries = {"home": "START", "synth": "SYNTH", "sequencer": "SEQ", "patchbay": "PATCH", "lua": "LUA"}
editors = []
for tab in list(entries)[1:]:
    fragment = (here / "pages" / (tab + ".html")).read_text()
    editors.append(f'<div class="view" id="{tab}" hidden>\n{fragment}\n</div>')
page = (here / "stage.html").read_text().replace("/*CONTROL*/", (here / "console.js").read_text())
page = page.replace("<!--EDITORS-->", "\n".join(editors))
for tab, name in entries.items():
    (out / (name + ".HTM")).write_text(page.replace("PAGE_DEFAULT", tab))
