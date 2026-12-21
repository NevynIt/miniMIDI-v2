"""Add the browser sound controls to web copies. Never repack or flash the drives."""

import base64
import json
import re
from pathlib import Path

LAB = Path(__file__).resolve().parents[1]
WEB = LAB / "web"
DEMOS = {
    "artifacts/Studio.html": "tour",
    "artifacts/First-Light.html": "tour",
    "artifacts/apc.html": "apc",
    "artifacts/miniMIDI-Studio.html": "studio",
}
EXAMPLES = {
    "/pocket/": "demo/start.html",
    "/duet/": "engine/duet/start.html",
    "/duet/APC.HTM": "artifacts/apc.html",
    "/duet/guide.html": "usb-host/cheatsheet.html",
    "/drive/": "pico-drive/example/start.html",
    "/role/": "r50/start.html",
}
PAGES = {
    "build/studio/START.HTM": "studio",
    "build/studio/APC.HTM": "apc",
    "build/ensemble/APC.HTM": "apc",
    **{
        f"build/ensemble/{name}.HTM": "ensemble"
        for name in ("START", "SEQ", "SYNTH", "PATCH", "LUA")
    },
    "r88/START.HTM": "solo",
    "demo/start.html": "pocket",
    "engine/duet/start.html": "duet",
    "pico-drive/example/start.html": "lamp",
    "usb-host/cheatsheet.html": "guide",
    "r50/start.html": "role",
}
START = "<!-- miniMIDI web audio -->"
END = "<!-- end miniMIDI web audio -->"
BRAND = (
    '<a class="mm-brand" href="/minimidi" aria-label="miniMIDI index">'
    '<span aria-hidden="true">∿</span>&nbsp;miniMIDI</a>'
)


def clips(kind, embed):
    if kind in ("studio", "ensemble"):
        if embed:
            # The portable desk already contains its synth. Include the examples
            # too, so no HTTP server is needed to audition a tab in file://.
            return {
                f"set{i}": "data:audio/mpeg;base64,"
                + base64.b64encode((WEB / f"audio/set{i}.mp3").read_bytes()).decode()
                for i in range(6)
            }
        return {f"set{i}": f"../audio/set{i}.mp3" for i in range(6)}
    if kind == "solo":
        return {"solo": "audio/solo.wav"}
    if kind in ("duet", "guide"):
        return {"duet": "../duet.wav"}
    return {}


def decorate(html, kind, embed=False):
    if START in html:
        a, b = html.index(START), html.index(END) + len(END)
        html = html[:a] + html[b:]
    if 'class="mm-brand"' not in html:
        if kind in ("studio", "ensemble"):
            html = html.replace(
                'class="brand" href="#home"',
                'class="brand" href="/minimidi" aria-label="miniMIDI index"',
                1,
            )
        elif kind == "lamp":
            html = html.replace("<h1>", f"<header>{BRAND}</header><h1>", 1)
        elif kind == "role":
            html = re.sub("<a href=.*?</a>", f"<header>{BRAND}</header>", html, count=1)
        elif kind == "guide":
            # The guide is a fixed-width printable source. Keep that layout
            # out of the web header and let the pad rows reflow on phones.
            html = html.replace(
                "<title>",
                '<meta name="viewport" content="width=device-width, initial-scale=1"><title>',
                1,
            )
            html = html.replace("<main>", '<main class="mm-guide">', 1)
            html = html.replace("span{", "section span{").replace(
                "span:", "section span:"
            )
            html = html.replace("<header>Duet", f"<header>{BRAND} Duet", 1)
            html = html.replace(
                "</style>",
                """
            .mm-guide {width:min(1020px,100%);margin:auto}
            @media (max-width:780px) {
              .mm-guide {padding:18px;font-size:16px;line-height:1.55}
              .mm-guide header {font-size:21px}
              .mm-guide section {display:grid;grid-template-columns:repeat(4,1fr);gap:4px}
              .mm-guide section > * {font-size:13px}
              .mm-guide i {width:44px;height:44px;line-height:42px}
              .mm-guide i::after {left:18px}
            }
            </style>""",
                1,
            )
        elif kind != "solo":
            html = re.sub(r"<b>∿ miniMIDI( Studio)?</b>", BRAND, html, count=1)
            html = html.replace("∿ miniMIDI / ", BRAND + " / ", 1)
    assert 'href="/minimidi"' in html and "<header" in html, kind
    # Gate the physical monitor and the simulated audio worklet at their last
    # hop. Do not modify the mixer, gain automation, input meters or routing.
    html = re.sub(
        r"\.connect\((ctx|context|probe)\.destination\)",
        r".connect(mmSound.output(\1))",
        html,
    )
    html = html.replace("<audio id=", "<audio muted id=")
    html = html.replace("Mute monitor", "Close input").replace(
        "Unmute monitor", "Open input"
    )
    html = html.replace("Enable audio", "Open USB input").replace(
        "Mute audio", "Close USB input"
    )
    if kind == "apc" and "window.mmTrace?." not in html:
        html = html.replace(
            "Simulated devices · no MIDI or audio leaves this page.",
            "Local preview follows the selected routes and knobs. Live MIDI is separate.",
        )
        html = html.replace(
            '|| "No active destination");',
            '|| "No active destination");\n      if (!live) window.mmTrace?.(i);',
            1,
        )
        assert "window.mmTrace?." in html
    if kind == "solo":
        html = html.replace("WASM · silent simulation", "WASM · browser preview")
        html = html.replace(
            "This page never opens a microphone or speakers.",
            "The sample uses a local render. No microphone is needed.",
        )
    if embed and kind == "studio":
        # A standalone desk opens its own APC companion as a blob.
        files = re.search(r"const files = (\{.*\});", html)
        links = json.loads(files[1])
        links["APC.HTM"][1] = base64.b64encode(
            (LAB / "artifacts/apc.html").read_bytes()
        ).decode()
        html = html[: files.start(1)] + json.dumps(links) + html[files.end(1) :]
    extra = (
        (WEB / "demos.js")
        .read_text()
        .replace('"studio" /*PAGE_KIND*/', json.dumps(kind))
        .replace("{} /*PAGE_AUDIO*/", json.dumps(clips(kind, embed)))
    )
    block = (
        START
        + "<style>"
        + (WEB / "demos.css").read_text()
        + "</style><script>"
        + (WEB / "sound.js").read_text()
        + "</script><script>"
        + extra
        + "</script>"
        + END
    )
    end = re.search(r"</body>|</html>", html, re.IGNORECASE)
    at = end.start() if end else len(html)
    return html[:at] + block + html[at:]


def content(path):
    raw = (LAB / path).read_bytes()
    if path in PAGES:
        return decorate(raw.decode(), PAGES[path]).encode()
    return raw


if __name__ == "__main__":
    for name, kind in DEMOS.items():
        page = LAB / name
        page.write_text(decorate(page.read_text(), kind, embed=True))
