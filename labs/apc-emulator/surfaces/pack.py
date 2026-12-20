"""Pack the playable workbench into a single local file, including the stock engine."""
import base64
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
web = root / "web"
html = (web / "surfaces.html").read_text(encoding="utf-8")
css = (web / "surfaces/demo.css").read_text(encoding="utf-8")
html = html.replace('<link rel="stylesheet" href="./surfaces/demo.css">', f"<style>{css}</style>")
replay = base64.b64encode((web / "surfaces/r66.json").read_bytes()).decode("ascii")
html = html.replace("./surfaces/r66.json", "data:application/json;base64," + replay)
scripts = []
for name in re.findall(r'<script defer src="\./(.*?)"></script>', html):
    source = (web / name).read_text(encoding="utf-8")
    assert "</script" not in source.lower()
    html = html.replace(f'<script defer src="./{name}"></script>', "")
    scripts.append(f"<script>\n{source}\n</script>")
assert len(scripts) == 9
license_text = (root.parents[1] / "LICENSE").read_text(encoding="utf-8")
out = root / "build" / "APC-Surfaces.html"
out.parent.mkdir(exist_ok=True)
out.write_text(html.replace("</body>", "\n".join(scripts) + f"\n<!--\n{license_text}\n-->\n</body>"), encoding="utf-8")
print(out, out.stat().st_size, "bytes")
files = out.with_name("APC-Files.html")
files.write_text(out.read_text(encoding="utf-8").replace("<body>", "<body data-files>"), encoding="utf-8")
print(files, files.stat().st_size, "bytes")
