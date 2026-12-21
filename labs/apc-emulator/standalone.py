"""Pack the monitor, including its component download, for offline use."""
from pathlib import Path

root = Path(__file__).parent
web = root / "web"
html = (web / "index.html").read_text(encoding="utf-8")
html = html.replace('href="./live/"', 'href="https://nevynit.github.io/miniMIDI-v2/apc-emulator/live/"')
css = (web / "example.css").read_text(encoding="utf-8")
html = html.replace('<link rel="stylesheet" href="./example.css">', f"<style>{css}</style>")

scripts = []
for name in ["preview.js", "apc-key-25.js", "example.js"]:
    tag = f'<script defer src="./{name}"></script>'
    source = (web / name).read_text(encoding="utf-8")
    assert html.count(tag) == 1 and "</script" not in source.lower()
    html = html.replace(tag, "")
    scripts.append(f'<script id="{name}">{source}</script>')

scripts.append("""<script>
  const link = document.querySelector(".download");
  const source = document.getElementById("apc-key-25.js").textContent;
  link.href = URL.createObjectURL(new Blob([source], { type: "text/javascript" }));
  link.download = "apc-key-25.js";
</script>""")
out = root / "build" / "APC-Key-25.html"
out.parent.mkdir(exist_ok=True)
out.write_text(html.replace("</body>", "\n".join(scripts) + "\n</body>"), encoding="utf-8")
print(out)

# Mirror the repository example inside the static web root and the gallery.
pair = (root / "example.html").read_text().replace("./web/apc-key-25.js", "./apc-key-25.js")
(web / "pair.html").write_text(pair)
