"""Pack the playable workbench into a single local file, including the stock engine."""
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
web = root / "web"
html = (web / "surfaces.html").read_text(encoding="utf-8")
css = (web / "surfaces/demo.css").read_text(encoding="utf-8")
html = html.replace('<link rel="stylesheet" href="./surfaces/demo.css">', f"<style>{css}</style>")
scripts = []
for name in re.findall(r'<script defer src="\./(.*?)"></script>', html):
    source = (web / name).read_text(encoding="utf-8")
    assert "</script" not in source.lower()
    html = html.replace(f'<script defer src="./{name}"></script>', "")
    scripts.append(f"<script>\n{source}\n</script>")
assert len(scripts) == 8
license_text = (root.parents[1] / "LICENSE").read_text(encoding="utf-8")
out = root / "build" / "APC-Surfaces.html"
out.parent.mkdir(exist_ok=True)
out.write_text(html.replace("</body>", "\n".join(scripts) + f"\n<!--\n{license_text}\n-->\n</body>"), encoding="utf-8")
print(out, out.stat().st_size, "bytes")
