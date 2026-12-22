"""Pack the offline R105 player, chart, original bank credits and deterministic fixtures."""
from pathlib import Path
import base64
import json
import sys

sys.path.insert(0, str(Path("tools").resolve()))
from sound_header import with_sound

src, out = Path("r106"), Path("build/r106")
page = with_sound((src / "index.html").read_text())
css = (src / "style.css").read_text()
credits = (out / "r105/apc-emulator/r101/r99/LICENSE.TXT").read_text()
for font in ("Plex", "Space"):
    fonts = Path("web/fonts")
    credits += "\n" + (fonts / f"{font}-LICENSE.txt").read_text()
    data = base64.b64encode((fonts / f"{font}.woff2").read_bytes()).decode()
    css = css.replace(font + ".woff2", "data:font/woff2;base64," + data)
page = page.replace('<link rel="stylesheet" href="style.css">',
                    '<style>' + css + '</style><!--\n' + credits.replace("--", "—") + '\n-->')
tables = {f.name: f.read_text() for f in sorted((src / "fixtures").glob("*.csv"))}
for script in [out / "r105/live.js", src / "page.js"]:
    js = script.read_text().replace('/*FIXTURES*/{}', json.dumps(tables))
    page = page.replace(f'<script src="{script.name}"></script>',
                        '<script>\n' + js.replace('</script>', r'<\/script>') + '\n</script>')
bundle = out / "Two-bars-clear.html"
bundle.write_text(page)
if "--install" in sys.argv:
    dist = Path("dist")
    dist.mkdir(exist_ok=True)
    stage = out / "rehearsal.new"
    stage.write_text(page)
    stage.replace(dist / "rehearsal.html")
