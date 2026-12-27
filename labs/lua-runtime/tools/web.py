"""Bundle the workbench with its actual WASM engine. Also works offline via file://."""

import json
import pathlib
import shutil
from html import escape

from sound import with_sound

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

links = []
tide = root / "build-web/tide/tide_web.js"
if tide.exists():
    # The hosted demo has no serial, device chooser or capture path.
    folder = root / "tide"
    page = (folder / "standalone.html").read_text()
    notices = "\n\n".join(
        (root / f).read_text()
        for f in (
            "tide/duet/LICENSE",
            "tide/duet/vm/NOTICE.md",
            "vendor/LUA-LICENSE.txt",
        )
    )
    page = page.split("<!--board-->")[0] + (
        "<details><summary>Credits and licenses</summary>"
        '<pre style="white-space:pre-wrap;overflow-wrap:anywhere">'
        + escape(notices)
        + "</pre></details></body></html>"
    )
    page = (
        page.split("<!--device-->")[0]
        + '<p id="info" role="status">Loading the Fixed16 duet…</p>'
        + page.split("<!--end-device-->")[1]
    )
    panel = (root / "ensemble/page.html").read_text()
    assert (root / "ensemble/show.lua").read_text().strip() in panel
    panel = (
        panel.replace("Run the duet on Pico.", "Run the duet in your browser.")
        .replace("Pico console", "Lua console")
        .replace("Connect Pico, then play", "Play")
        .replace("Connect Pico", "Loading…")
        .replace("Waiting for board readback", "Loading the patches…")
    )
    page = (
        page.replace("<!--studio-->", '<a href="../">Lua studio</a>')
        .replace("Live USB input spectrum", "Recent stereo peaks")
        .replace("<!--PAGE-->", panel)
        .replace(
            "/*SCRIPT*/", tide.read_text() + "\n" + (folder / "browser.js").read_text()
        )
    )
    target = root / "dist/tide"
    target.mkdir(exist_ok=True)
    (target / "index.html").write_text(with_sound(page))
    links.append(
        '<a href="tide/" style="color:var(--mint)">Tide · Play a Lua duet ↗</a>'
    )

recall = root / "build-r93/wasm/recall.js"
if recall.exists():
    folder = root / "r93"
    for file in ("snapshot.lua", "macro.lua", "trace.csv", "matrix.csv", "arm.json"):
        shutil.copyfile(folder / "results" / file, root / "dist" / ("r93-" + file))
    page = (folder / "index.html").read_text()
    for marker, content in [
        ("style", (folder / "style.css").read_text()),
        ("engine", recall.read_text()),
        ("app", (folder / "app.js").read_text()),
    ]:
        page = page.replace(
            "<!--" + marker + "-->", content.replace("</script>", "<\\/script>")
        )
    (root / "dist/r93.html").write_text(with_sound(page))
    links.append(
        '<a href="r93.html" style="color:var(--mint)">R93 · Snapshot or macro? ↗</a>'
    )

surface = root / "build-r86/wasm/surfaces.js"
if surface.exists():
    folder = root / "r86"
    records = folder / "results"
    for file in (
        "trace.csv",
        "midi.csv",
        "runs.csv",
        "arm.json",
        "rescue.csv",
        "misses.csv",
    ):
        shutil.copyfile(records / file, root / "dist" / ("r86-" + file))
    data = {
        "host": json.loads((records / "summary.json").read_text()),
        "arm": json.loads((records / "arm.json").read_text()),
    }
    page = (folder / "index.html").read_text()
    for marker, content in [
        ("metrics", json.dumps(data)),
        ("style", (folder / "style.css").read_text()),
        ("engine", surface.read_text()),
        ("app", (folder / "app.js").read_text()),
    ]:
        page = page.replace(
            "<!--" + marker + "-->", content.replace("</script>", "<\\/script>")
        )
    (root / "dist/r86.html").write_text(with_sound(page))
    links.append(
        '<a href="r86.html" style="color:var(--mint)">R86 · Atlas surfaces ↗</a>'
    )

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
    (root / "dist/r69.html").write_text(with_sound(simulator))
    capture = json.loads((root / "r43/results/trial.json").read_text())
    report = (
        (root / "r43/index.html")
        .read_text()
        .replace("<!--capture-->", json.dumps(capture).replace("<", "\\u003c"))
    )
    (root / "dist/r43.html").write_text(with_sound(report))
    links.extend(
        [
            '<a href="r43.html" style="color:inherit">R43 · USB + UART bench log ↗</a>',
            '<a href="r69.html" style="color:inherit">R69 · Try three consoles ↗</a>',
        ]
    )
if (root / "build-r118/console.js").exists():
    import runpy
    runpy.run_path(str(root / "r118/package.py"),run_name="__main__")
    links.insert(0, '<a href="r118.html" style="color:var(--mint)">R118 · Did the edit land? ↗</a>')

if (root / "build-r107/afterglow.js").exists():
    import runpy
    runpy.run_path(str(root / "r107/package.py"), run_name="__main__")
    links.insert(0, '<a href="r107.html" style="color:var(--mint)">R107 · Play Afterglow ↗</a>')

if (root / "build-r129/motion.js").exists():
    import runpy
    runpy.run_path(str(root / "r129/package.py"), run_name="__main__")
    links.insert(0, '<a href="r129.html" style="color:var(--mint)">R129 · Teach the band ↗</a>')

if (root / "r260/build/r260.html").exists():
    shutil.copyfile(root / "r260/build/r260.html", root / "dist/r260.html")
    links.insert(0, '<a href="r260.html" style="color:var(--mint)">R260 · Catch the knob ↗</a>')

if (root / "r261/build/r261.html").exists():
    shutil.copyfile(root / "r261/build/r261.html", root / "dist/r261.html")
    links.insert(0, '<a href="r261.html" style="color:var(--mint)">R261 · Lua lets go ↗</a>')

bar = ""
if links:
    bar = (
        '<div class="row" style="flex-wrap:wrap;gap:8px 22px;padding-top:14px">'
        + "".join(links)
        + "</div>"
    )
(root / "dist/index.html").write_text(with_sound(html.replace("<!--r69-->", bar)))
