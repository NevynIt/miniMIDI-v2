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

# Publish the rehearsal only when the local WASM target is present.
rehearsal = root / "build-r69/wasm/rehearsal.js"
if rehearsal.exists():
    import shutil

    for src, dst in [
        (rehearsal, "r69.js"),
        (root / "r69/index.html", "r69.html"),
        (root / "r69/transcript.txt", "r69.txt"),
    ]:
        shutil.copyfile(src, root / "dist" / dst)
    html = html.replace(
        "<!--r69-->",
        '<a href="r69.html" style="color:inherit">R69 · Three consoles ↗</a>',
    )
(root / "dist/index.html").write_text(html.replace("<!--r69-->", ""))
