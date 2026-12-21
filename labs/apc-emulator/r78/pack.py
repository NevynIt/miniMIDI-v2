"""Ship adapter, ABI and WASM together. Inline the whole walkthrough for file: use."""
import base64
from pathlib import Path

web = Path("web")
out = Path("build/r78")
source = web / "set"
notice = Path("r78/FatFs-LICENSE").read_text() + "\n/*\n" + Path("GRIDPICO-LICENSE").read_text() + "\n*/"
bundle = "\n;\n".join([notice, (out/"engine.js").read_text(), (web/"surfaces/markings.js").read_text(), (web/"file-pads.js").read_text(), *[(source/name).read_text() for name in ("session.js", "card.js", "play.js")]])
target = source / "night-r78.js"
tmp = out / "night-r78.tmp"
tmp.write_text(bundle)
tmp.replace(target)
html = (web/"set.html").read_text()
html = html.replace('<link rel="stylesheet" href="./file-pads.css">', "<style>" + (web/"file-pads.css").read_text() + "</style>")
scripts = []
for name in ("preview.js", "apc-key-25.js", "set/night-r78.js"):
    data = (web/name).read_text()
    assert "</script" not in data.lower()
    scripts.append("<script>\n" + data + "\n</script>")
    html = html.replace(f'<script defer src="./{name}"></script>', "")
html = html.replace('<link rel="stylesheet" href="./set/look.css">', "<style>" + (source/"look.css").read_text() + "</style>")
replay = base64.b64encode((source/"r61.json").read_bytes()).decode()
html = html.replace("./set/r61.json", "data:application/json;base64," + replay)
html = html.replace("</body>", "\n".join(scripts) + "\n</body>")
Path("build/APC-Night-8.html").write_text(html)

for variant in ("grid", "keys"):
    Path(f"build/APC-{variant}.html").write_text(
        html.replace("<body>", f'<body data-slots="{variant}" data-no-oled>'))
