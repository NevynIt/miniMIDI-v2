"""Package the WASM player and the exact first two bars of both R127 senders."""
from pathlib import Path
import base64
import csv
import json
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

src, build = Path("r125"), Path("build/r125")
page = with_sound((src / "index.html").read_text())
css = (src / "style.css").read_text()
credits = Path("build/r106/r105/apc-emulator/r101/r99/LICENSE.TXT").read_text()
for font in ("Plex", "Space"):
    fonts = Path("web/fonts")
    credits += "\n" + (fonts / f"{font}-LICENSE.txt").read_text()
    data = base64.b64encode((fonts / f"{font}.woff2").read_bytes()).decode()
    css = css.replace(font + ".woff2", "data:font/woff2;base64," + data)
page = page.replace('<link rel="stylesheet" href="style.css">',
                    '<style>' + css + '</style><!--\n' + credits.replace("--", "—") + '\n-->')

# Omit only all-zero spans. Preserve each signed stereo code and exact gate.
data = {key: (src / "fixtures" / (key + ".csv")).read_text() for key in ["routes", "chord", "hesitation", "trade", "canon"]}
with (src / "fixtures/canon.csv").open() as f:
    data["notes"] = [[r[0], *map(int, r[1:])] for r in list(csv.reader(f))[1:]]
for role in "AC":
    prefix = build / "canon" / ("0-" + role)
    pcm = prefix.with_suffix(".out").read_bytes()[:192000*4]
    assert len(pcm) == 192000*4
    spans = [(a, b) for r, a, b, _, _ in data["notes"] if r == role]
    for line in prefix.with_suffix(".log").read_text().splitlines()[1:]:
        _, kind, frame, *_ = line.split()
        if kind == "P" and int(frame) < 192000:
            spans.append((int(frame), int(frame)+32))
    data[role] = []
    check = bytearray(len(pcm))
    for a, b in sorted(spans):
        block = pcm[4*a:4*b]
        data[role].append([4*a, base64.b64encode(block).decode()])
        check[4*a:4*b] = block
    assert check == pcm

for script in [build / "answer.js", src / "take.js", src / "page.js"]:
    js = script.read_text().replace('/*STAGE*/{}', json.dumps(data, separators=(',', ':')))
    page = page.replace(f'<script src="{script.name}"></script>',
                        '<script>\n' + js.replace('</script>', r'<\/script>') + '\n</script>')
(build / "After-you.html").write_text(page)
if "--install" in sys.argv:
    dist = Path("dist")
    dist.mkdir(exist_ok=True)
    stage = build / "after-you.new"
    stage.write_text(page)
    stage.replace(dist / "after-you.html")
