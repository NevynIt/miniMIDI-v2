"""Bundle the same sequencer surface into the offline drive or a separate host rehearsal."""
import argparse
import base64
import json
from pathlib import Path
from sound_header import with_sound

parser = argparse.ArgumentParser()
parser.add_argument("--rehearsal", action="store_true")
args = parser.parse_args()
source = lambda name: Path(name).read_text()
license_text = source("../../LICENSE") + "\n" + source("../usb-descriptors/dsp-vm/NOTICE.md")
page = source("ensemble/page.html")
page = page.replace("'Prism'", "'Keys'").replace("'USB A'", "'USB MIDI'")
page = page.replace("Play on Keys A.", "Play the pads or use A S D F G H J K.")
stage = with_sound(source("pico/stage.html"))
assert stage.count("<!-- SCORE -->") == stage.count("/* SERIAL */") == 1
script = source("pico/stage.js")
if args.rehearsal:
    wasm = base64.b64encode(Path("build/train.wasm").read_bytes()).decode()
    script += source("web/train.js").replace("WORKLET_SOURCE", json.dumps(source("web/train-worklet.js")))
    script = script.replace("WASM_DATA", json.dumps(wasm))
    stage = stage.replace("Pico · 01", "Browser · 01").replace("Live from the Pico", "Fixed16 rehearsal")
    stage = stage.replace("Connect Pico", "Start show").replace('<button id="listen">USB input</button>', "")
    stage = stage.replace("The show starts on power-up", "Your front row seat").replace("USB ·", "WASM ·")
    stage = stage.replace("Connect to the board in Chrome or Edge. Choose USB input, then enable sound to listen.",
                          "Enable sound and start the show. Tap a step to change the groove.")
    stage = stage.replace("Closing this page leaves the band playing.", "Closing this page ends the rehearsal.")
    stage = stage[:stage.index(' <div id="monitor"')] + stage[stage.index(' <p hidden id="notice"'):]
    page = page.replace("Connect Pico to read the score.", "Press Start show to play.")
    page = page.replace("the Pico", "the player").replace("The Pico", "The player").replace("on Pico", "in the score")
    out = Path("dist/night-train.html")
    stage += "\n<!--\n" + license_text + "\n-->\n"
else:
    script += source("pico/board.js")
    out = Path("build/START.HTM")

out.parent.mkdir(exist_ok=True)
if not args.rehearsal:
    (out.parent/"LICENSE.TXT").write_text(license_text)
stage = stage.replace("/* SERIAL */", script).replace("<!-- SCORE -->", page)
out.write_text(stage)
print(out, out.stat().st_size, "bytes")
