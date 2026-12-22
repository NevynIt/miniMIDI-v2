"""Pack the playable workbenches with their stock engine and synthetic replay."""
import base64
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
web = root / "web"
build = root / "build"
build.mkdir(exist_ok=True)
license_text = (root.parents[1] / "LICENSE").read_text(encoding="utf-8")


def pack(source, stylesheet, fixture, count):
    html = (web / source).read_text(encoding="utf-8")
    html = html.replace('<link rel="stylesheet" href="./file-pads.css">', "<style>" + (web / "file-pads.css").read_text() + "</style>")
    css = (web / stylesheet).read_text(encoding="utf-8")
    html = html.replace(f'<link rel="stylesheet" href="./{stylesheet}">', f"<style>{css}</style>")
    replay = base64.b64encode((web / fixture).read_bytes()).decode("ascii")
    html = html.replace("./" + fixture, "data:application/json;base64," + replay)
    scripts = []
    for name in re.findall(r'<script defer src="\./(.*?)"></script>', html):
        js = (web / name.split("?")[0]).read_text(encoding="utf-8")
        assert "</script" not in js.lower()
        html = html.replace(f'<script defer src="./{name}"></script>', "")
        scripts.append(f"<script>\n{js}\n</script>")
    assert len(scripts) == count + 1  # shared sound preview
    return html.replace("</body>", "\n".join(scripts) + f"\n<!--\n{license_text}\n-->\n</body>")


def write(name, html):
    out = build / name
    out.write_text(html, encoding="utf-8")
    print(out, out.stat().st_size, "bytes")


session = pack("surfaces.html", "surfaces/demo.css", "surfaces/r66.json", 11)
write("APC-Surfaces.html", session)
write("APC-Files.html", session.replace("<body>", "<body data-files>"))
write("APC-Chooser.html", pack("map.html", "map/look.css", "map/replay.json", 2))
