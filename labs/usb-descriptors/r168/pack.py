"""Reproduce the portable Studio shell without rebuilding or growing drive firmware."""

import base64
import hashlib
import json
import pathlib
import subprocess

P = pathlib.Path
src = P("r168")
v = P("build/r168/r164")
out = P("artifacts/miniMIDI-Studio.html")
shell = "2135009f55b1ae708fd3b76b2b631fc13e95f750"
portable = P("inputs/Studio-shell.html")
source = (
    portable.read_bytes()
    if portable.exists()
    else subprocess.check_output(
        ["git", "show", shell + ":labs/usb-descriptors/" + str(out)]
    )
)
assert (
    hashlib.sha256(source).hexdigest()
    == "c4f45ef139413cd84117625b106a103b4b0b7b06f31a6611eaa54738d9dfcd2a"
)
html = source.decode()
out.parent.mkdir(exist_ok=True)


def replace(a, b):
    global html
    assert html.count(a) == 1, a
    html = html.replace(a, b)


def asset(path):
    return base64.b64encode((v / path).read_bytes()).decode()


sums = {
    path: digest
    for digest, path in (
        line.split()
        for line in (v / "results/baseline.sha256").read_text().splitlines()
    )
}
assets = {
    "live": asset("build/studio.wasm"),
    "check": asset("build/check.wasm"),
    "project": asset("reference/Crossing.mmp"),
    "hashes": {
        name: sums["build/" + path]
        for name, path in zip(
            ["events", "pcm", "after"], ["events.bin", "take.pcm", "After.mmp"]
        )
    },
}
a = '<a href="#home">Perform</a>'
replace(a, a + '<a href="#crossing">Crossing</a>')
a = '["synth", "patchbay", "sequencer", "lua", "home"]'
replace(a, a[:-1] + ', "crossing"]')

a = "<script>\n      Ensemble.openPage();"
replace(a, (src / "view.html").read_text() + a)
replace(
    "if (state.boot) show(state);",
    'if (state.boot || active === "crossing") show(state);',
)
# Extend the existing simulated Pico worker. Its audio clock still drives both engines.
a = 'new Blob([await new Response(stream).arrayBuffer()], { type: "text/javascript" })'
replace(
    a,
    """new Blob([window.crossingWorker(await new Response(stream).text())], { type: "text/javascript" })""",
)
replace(
    "</body>",
    '<script id="x1-assets" type="application/json">'
    + json.dumps(assets, separators=(",", ":"))
    + '</script><script id="x1-device">'
    + (src / "endpoint.js").read_text()
    + "</script><script>"
    + (src / "board.js").read_text()
    + (src / "view.js").read_text()
    + "</script></body>",
)
out.write_text(html)
print(out, out.stat().st_size)
