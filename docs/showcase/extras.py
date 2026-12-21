"""Publish the self-contained concert and stock-board downloads."""

from html import escape
from pathlib import Path
import re
from shutil import copyfile
import struct
import sys


def concert(out):
    web = Path("labs/usb-descriptors/web")
    html = (web / "index.html").read_text()
    js = (web / "app.js").read_text()
    # Standalone trace and local render. No device controls or server client.
    brand = html[html.index('<a class="brand"'):html.index('<nav aria-label="Workspace">')]
    start = html.index('<section id="concert-view"')
    panel = html[start:html.index('</section>', start)].replace(' hidden aria-labelledby', ' aria-labelledby')
    replay = js[js.index("const concert ="):js.index("// R50 uses")]
    helpers = []
    for name in ("$", "$$", "number", "sequence"):
        helpers.append(next(line for line in js.splitlines() if line.startswith(f"const {name} = ")))
    script = "\n".join(helpers + [replay])
    if any(token in script for token in ("fetch(", "/api/", "WebSocket", "navigator.")):
        raise ValueError("Check replay for non-static dependencies")
    script = (web / "sound.js").read_text() + "\n" + script + """
mmSound.configure("Hear cue", concert.audition, "Play Afterglow from the selected cue.");
"""
    dest = out / "afterglow"
    dest.mkdir()
    copyfile(web / "style.css", dest / "style.css")
    (dest / "audio").mkdir()
    copyfile(web / "audio/afterglow.mp3", dest / "audio/afterglow.mp3")
    (dest / "index.html").write_text(f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Afterglow · Concert replay · miniMIDI</title>
<link rel="stylesheet" href="style.css">
<body class="in-concert"><header><div class="shell mast">{brand}
<span class="r29-badge">Local render</span></div></header>
<main class="shell">{panel}</section></main>
<script>{script}</script></body></html>
""")


def rig_links(out):
    """Offer the standalone rehearsals without the server-only MIDI room."""
    rig = out / "virtual-rig"
    views = rig / "views.js"
    js = views.read_text()
    js, count = re.subn(r'<a class="roomLink"[^>]+>[^<]+</a>', '', js)
    if count != 1:
        raise ValueError("Check Virtual Rig links before publishing")
    js = js.replace("data-midi-room", "data-rehearsals")
    for route, file in (("r21/", "Stack.html"), ("r48/", "Rehearsal.html"), ("r89/", "Patch-views.html")):
        if not (rig / file).is_file() or f'href="{route}"' not in js:
            raise ValueError(file)
        js = js.replace(f'href="{route}"', f'href="{file}"')
    views.write_text(js)
    for name in ("index.html", "patchbay.html"):
        page = rig / name
        page.write_text(page.read_text().replace("<body ", "<body data-rehearsals data-patch-views ", 1))


def check_public(out):
    """Fail the static export if it starts shipping bench or room resources."""
    for path in out.rglob("*"):
        parts = path.relative_to(out).parts
        if "webcam" in parts or parts[:2] == ("virtual-rig", "r11") or path.name == "latest.jpg":
            raise ValueError(f"Private asset in gallery: {path}")
        if path.suffix in {".js", ".mjs", ".html", ".css"}:
            if re.search(r"/webcam/|latest\.jpg|new\s+WebSocket\s*\(|href=[\"'](?:[^\"']*/)?r11/", path.read_text()):
                raise ValueError(f"Private endpoint in gallery: {path}")


def firmware(out):
    # Limit direct downloads to the plain-board table. The separate USB host
    # builds require additional equipment and have their own setup guide.
    table = Path("labs/README.md").read_text().split("## UF2 downloads\n", 1)[1].split("\n\n**Standalone USB host", 1)[0]
    dest = out / "firmware"
    dest.mkdir()
    rows = []
    for row in table.splitlines():
        if not row.startswith("| ["):
            continue
        _, title, pico, pico2, *_ = row.split("|")
        label = title.split("]")[0].strip()[1:]
        cells = [f'<span>{escape(label)}</span>']
        for field, board, family in ((pico, "Pico", 0xe48bff56), (pico2, "Pico 2", 0xe48bff59)):
            if field.strip() == "Unavailable":
                cells.append("<span>—</span>")
                continue
            url = field.split("(")[1].split(")")[0]
            path = url.removeprefix("https://raw.githubusercontent.com/NevynIt/miniMIDI-v2/main/")
            if not re.fullmatch(r"labs/[a-z0-9-]+/artifacts/[\w.-]+\.uf2", path):
                raise ValueError(url)
            src = Path(path)
            data = src.read_bytes()
            ids = {struct.unpack_from("<I", data, i+28)[0] for i in range(0, len(data), 512)}
            if len(data) % 512 or family not in ids or ids - {family, 0xe48bff57}:
                raise ValueError(f"Check UF2 board family for {src}")
            target = dest / src.name
            if target.exists():
                raise FileExistsError(target)
            copyfile(src, target)
            cells.append(f'<a href="firmware/{src.name}" download aria-label="{escape(label)} · {board} UF2">{board} ↓</a>')
        rows.append('<div class="download">' + "".join(cells) + "</div>")
    index = out / "index.html"
    html = index.read_text()
    if not rows or "<!-- UF2 -->" not in html:
        raise ValueError("Missing firmware table or insertion point")
    index.write_text(html.replace("<!-- UF2 -->", "\n".join(rows)))


if __name__ == "__main__":
    root = Path(sys.argv[1])
    concert(root)
    firmware(root)
    rig_links(root)
