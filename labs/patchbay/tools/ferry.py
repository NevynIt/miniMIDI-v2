"""One offline PC edition with the board's controls and the Fixed16 WASM player."""
import base64
from pathlib import Path


def replace_block(html, start, end, text):
    before, rest = html.split(start)
    _, after = rest.split(end)
    return before + text + after


root = Path(__file__).resolve().parents[1]
html = (root / "pico/start.html").read_text()
browser = (root / "pico/browser.js").read_text()
module = base64.b64encode((root / "build/ferry.wasm").read_bytes()).decode()
html = replace_block(html, "// BEGIN BOARD TRANSPORT", "// END BOARD TRANSPORT",
                     browser.replace("FERRY_WASM", module))
html = replace_block(html, "<!-- BEGIN INPUT PANEL -->", "<!-- END INPUT PANEL -->", """<input hidden type="file" id="file" accept="audio/*" aria-label="Load audio file">
<section id="monitor" class="panel row" hidden>
  <strong id="filename" style="overflow-wrap:anywhere"></strong>
  <span class="note">Looping into Playback L / R. Tap a cable to hear it.</span>
  <button id="remove">Remove</button>
</section>
""")
for source, target in [
    ("Live from Pico", "Browser edition"),
    ("Connect Pico", "Start audio"),
    ("Disconnected", "Ready"),
    (">Listen</button", ">Load loop</button"),
    ("MIDI A and B send notes out to the computer.", "MIDI A and B show the last note and count below."),
    ("Connect the Pico for live routing. The music runs on the board.",
     "Press Start audio to play. Load an audio file to try the Playback rows."),
]:
    assert source in html
    html = html.replace(source, target)
notice = (root.parents[1] / "LICENSE").read_text()
html = html.replace("</head>", "<!--\n" + notice + "-->\n</head>")
assert "navigator.serial" not in html and "getUserMedia" not in html
(root / "artifacts/Night-Ferry.html").write_text(html)
