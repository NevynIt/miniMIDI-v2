"""Bundle the workbench with its actual WASM engine. Also works offline via file://."""

import json
import pathlib
import shutil
from html import escape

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
    # Keep the JS URL for older open pages. New pages carry their matching Wasm
    # bundle so caches cannot pair a new UI with an older set of exports.
    for src, dst in [
        (rehearsal, "r69.js"),
        (root / "r69/transcript.txt", "r69.txt"),
        (root / "r43/results/transcript.txt", "r43.txt"),
    ]:
        shutil.copyfile(src, root / "dist" / dst)
    simulator = (
        (root / "r69/index.html")
        .read_text()
        .replace("<!--trace-->", escape((root / "r69/transcript.txt").read_text()))
        .replace(
            "<!--rehearsal-->",
            rehearsal.read_text().replace("</script>", "<\\/script>"),
        )
    )
    (root / "dist/r69.html").write_text(simulator)
    capture = json.loads((root / "r43/results/trial.json").read_text())
    report = (
        (root / "r43/index.html")
        .read_text()
        .replace("<!--capture-->", json.dumps(capture).replace("<", "\\u003c"))
    )
    (root / "dist/r43.html").write_text(report)
    html = html.replace(
        "<!--r69-->",
        '<div class="row" style="flex-wrap:wrap;gap:8px 22px;padding-top:14px">'
        '<a href="r43.html" style="color:var(--mint)">R43 · USB + UART bench log ↗</a>'
        '<a href="r69.html" style="color:inherit">R69 · Try three consoles ↗</a></div>',
    )
(root / "dist/index.html").write_text(html.replace("<!--r69-->", ""))
