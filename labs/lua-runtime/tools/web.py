"""Bundle the workbench with its actual WASM engine. Also works offline via file://."""

import pathlib

root = pathlib.Path(__file__).resolve().parents[1]
html = (root / "web/index.html").read_text()
for target, source in [
    ("theme", "web/style.css"),
    ("client", "web/app.js"),
    ("engine", "build-web/workbench.js"),
]:
    content = (root / source).read_text().replace("</script>", "<\\/script>")
    html = html.replace("<!--" + target + "-->", content)
credits = "\n\n".join(
    (root / file).read_text()
    for file in (
        "NOTICE.md",
        "vendor/LUA-LICENSE.txt",
        "vendor/dsp/NOTICE.md",
        "vendor/dsp/LICENSE",
    )
)
html = html.replace(
    "<!--credits-->", credits.replace("&", "&amp;").replace("<", "&lt;")
)
(root / "dist").mkdir(exist_ok=True)
(root / "dist/index.html").write_text(html)
