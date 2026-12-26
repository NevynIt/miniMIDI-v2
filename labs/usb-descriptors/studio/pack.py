"""One offline application with five entry points sharing the same USB connection."""

import base64
import gzip
import json
import os
import shutil
import subprocess
import zlib
from setup.prepare import generate, scripts
from pathlib import Path
from html import escape

root = Path("studio")
parts = root / "parts"
out = Path("build/studio")
out.mkdir(exist_ok=True)
generate(out)
for name in [
    "BAND.TXT",
    "BAND.TXT.inc",
    "HARMONY.DSP",
    "HARMONY.DSP.inc",
    "KNOBS.PDF",
    "APC.HTM",
    "BUILD.JS",
    "NOTICE.TXT",
]:
    shutil.copyfile(Path("build/ensemble") / name, out / name)
shutil.copyfile(parts / "show.lua", out / "SHOW.LUA")
shutil.copyfile(parts / "glass.rack", out / "GLASS.TXT")
subprocess.run(
    ["build/ensemble-pack/cli", "pack", out / "GLASS.TXT", out / "glass.bin"], check=True
)
for name, src in (("GLASS.TXT", "glass.bin"), ("SHOW.LUA", "SHOW.LUA")):
    binary = (out / src).read_bytes()
    if name == "SHOW.LUA":
        binary += bytes(1)
    (out / (name + ".inc")).write_text(",".join(map(str, binary)) + "\n")
shutil.copyfile(root / "AFTER.MMS", out / "AFTER.MMS")
project = json.loads((root / "AFTER.MMS").read_text())
image = bytes.fromhex(project["bytes"])
assert image[:4] == b"MMS1" and zlib.crc32(image[8:]) == int.from_bytes(image[4:8], "little")
(out / "AFTER.inc").write_text(",".join(map(str, image)) + "\n")
p = json.loads(Path("artifacts/duet.json").read_text())
p["strings"][2] = "miniMIDI Studio"
(out / "profile.json").write_text(json.dumps(p))
# The simulated device consumes exactly the same generated programs and score.
sim = root / "sim"
binary = Path("build/studio-sim")
emcmake = os.environ.get("EMCMAKE", "emcmake")
subprocess.run(
    [emcmake, "cmake", "-G", "Ninja", "-S", sim, "-B", binary, "-DCMAKE_BUILD_TYPE=Release"],
    check=True,
)
subprocess.run(["cmake", "--build", binary, "--parallel", "6"], check=True)
worker = (binary / "pico.js").read_bytes() + b"\n" + (sim / "worker.js").read_bytes()
packed = base64.b64encode(gzip.compress(worker, mtime=0)).decode()
tabs = {"home": "START", "synth": "SYNTH", "sequencer": "SEQ", "patchbay": "PATCH", "lua": "LUA"}
views = []
for tab in list(tabs)[1:]:
    fragment = (parts / (tab + ".html")).read_text()
    views.append(f'<div class="view" id="{tab}" hidden>\n{fragment}\n</div>')
page = (root / "stage.html").read_text().replace("/*CONTROL*/", (root / "terminal.js").read_text() + "\n" + (root / "console.js").read_text())
page = page.replace("/*SIMULATOR*/", (sim / "connect.js").read_text())
page = page.replace("PACKED_WORKER", packed)
page = page.replace("WORKLET_SOURCE", json.dumps((sim / "output.js").read_text()))
page = page.replace("/*MONITOR*/", (root / "monitor.js").read_text())
page = page.replace("/*PERFORM*/", (root / "perform.css").read_text()).replace(
    "<!--PERFORM-->", (root / "perform.html").read_text()
)
player = (root / "perform.js").read_text().replace("/*COVERS*/\n", (root / "covers.js").read_text())
page = page.replace("/*PLAYER*/", player)
page = page.replace(
    '<script src="BUILD.JS"></script>', "<script>" + (out / "BUILD.JS").read_text() + "</script>"
)
page = page.replace("AFTERGLOW_DRAFTS", json.dumps(project["editors"]).replace("<", "\\u003c"))
page = page.replace("<!--EDITORS-->", "\n".join(views))
page = page.replace("COVER_SCRIPTS", json.dumps(scripts).replace("<", "\\u003c"))
page = page.replace("TIDE_SETUP", escape(scripts[4]))
(out / "START.HTM").write_text(page.replace("PAGE_DEFAULT", "home"))
for tab, name in list(tabs.items())[1:]:
    url = "START.HTM#" + tab
    (out / (name + ".HTM")).write_text(
        f'<!doctype html><meta charset="utf-8"><title>miniMIDI Studio</title><meta http-equiv="refresh" content="0;url={url}"><a href="{url}">Open {tab} in miniMIDI Studio</a>'
    )
