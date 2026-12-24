"""Generate offline Studio from the R178 Android export and the pinned Studio shell."""

import base64
import hashlib
import json
import shutil
import sys
from pathlib import Path

src = Path(__file__).parent
base, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
manifest = {
    n.removeprefix("./"): h
    for h, n in (
        line.split(None, 1) for line in (base / "SHA256SUMS").read_text().splitlines()
    )
}


def read(name):
    data = (base / name).read_bytes()
    assert hashlib.sha256(data).hexdigest() == manifest[name], name
    return data


html = read("fixture.html").decode()


def replace(a, b):
    global html
    assert html.count(a) == 1, a
    html = html.replace(a, b)


replace("miniMIDI · Crossing", "miniMIDI Studio · Crossing 1.5")
replace(
    '<button id="brand">',
    '<a id="brand" target="_top" href="/minimidi" style="text-decoration:none;color:inherit">',
)
replace("Crossing</span></button>", "Studio 1.5</span></a>")
replace("click('brand',()=>tab(0));", "")
replace("Stop service", "End session")
replace(
    "Enable sound before locking. Playback and MIDI continue in the background. End session stops the service.",
    "Keep Studio in the foreground. Mute preserves playback. End session stops the engine.",
)
replace(
    "Touch uses APC A. Crossing virtual inputs are Keys, P85, APC B keys and panel. A USB assignment takes that role until removal. APC B feedback goes to its lights output.",
    "Touch uses APC A. Assign each controller port by ID. Choose APC B keys and panel separately.",
)
replace(
    '<pre id="usb">',
    '<button id="scan">Choose MIDI ports</button><label>MIDI out<select id="mout"></select></label><label>APC B lamps<select id="lamp"></select></label><pre id="usb">',
)
replace(
    ">APC B</option>", '>APC B keys</option><option value="106">APC B panel</option>'
)
replace(
    "<h2>Import a sample</h2>"
    + html.split("<h2>Import a sample</h2>")[1].split("</section>")[0],
    '<p>Use a prepared MMP for external samples. Loose file conversion is unavailable here.</p><button hidden id="wave"></button><button hidden id="library"></button>',
)
replace(
    "s[1]?(muted?'Unmute':'Mute'):'Enable sound'", "muted?'Enable sound':'Mute sound'"
)
replace("state[1]?api.mute(!muted):api.sound(true)", "api.mute(!api.silent())")
replace("<h2>Device projects</h2>", "<h2>Browser projects</h2>")
replace(
    '<small id="autosave">',
    '<a style="color:inherit" href="Guide.html" target="_blank">Studio guide ↗</a> · <a style="color:inherit" href="Classic.html" target="_blank">Classic editors + board remote ↗</a><br><small id="autosave">',
)
legacy = src.parent / "r168"
panel = (legacy / "view.html").read_text()
panel = panel[
    panel.index('<details id="x-board-box"') : panel.index('<output id="x-msg"')
]
replace("<h2>Controller session</h2>", "<h2>Controller session</h2>" + panel)
board = (legacy / "board.js").read_text()
board = (
    board[: board.index("    const check = crossingEndpoint")]
    + """    const opened=await validate(file);
"""
    + board[board.index("    const link = document.createElement") :]
)
board = board.replace(
    "const s = command();",
    'if(name==="patch" && program()>6) return output("Board v1 needs stock program 0–6"); const s = command();',
)

assets = ["player.wasm", "pack/Pocket.pcm", "pack/GM/TimGM6mb.sf2"] + [
    "pack/" + s + ".mmp"
    for s in ["Crossing", "Glass-Harbour", "Moon-Kite", "Red-Line", "Drum-Room"]
]
payload = json.dumps([base64.b64encode(read(n)).decode() for n in assets])
replace(
    "<script>'use strict';",
    "<script>"
    + read("player.js").decode()
    + "</script><script>\n(async()=>{\n"
    + board
    + (src / "host.js").read_text().replace("STUDIO_ASSETS", payload)
    + "\n})();</script><script>function launchStudio(){'use strict';",
)
replace(
    "paint();setInterval(paint,90);",
    """paint();setInterval(paint,90);
window.bindBoard(()=>slot,()=>state[255+slot]);
}""",
)
# Loading the controller happens after the asynchronous factory resolves.
replace(
    "})();</script><script>function launchStudio()",
    "})().catch(e=>{document.querySelector('#notice').textContent=e.message; console.error(e)});</script><script>function launchStudio()",
)
(out / "Studio.html").write_text(html)
classic = (src.parent / "artifacts/miniMIDI-Studio.html").read_text()
assert (
    hashlib.sha256(classic.encode()).hexdigest()
    == "702fbe9521a17772647d63388b015c5e535b72b291fb913cf39e3fb5df3ade48"
)
(out / "Classic.html").write_text(
    classic.replace(
        '<a href="#home">Perform</a>',
        '<a href="Studio.html" target="_blank">Studio 1.5 ↗</a><a href="#home">Perform</a>',
    )
)
shutil.copy(src / "Guide.html", out)
shutil.copy(src.parent / "artifacts/NOTICES.txt", out)
