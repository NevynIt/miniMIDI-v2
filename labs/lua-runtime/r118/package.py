"""One offline HTML file. Reuse the lab sound and home navigation controls."""

from html import escape
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
from sound import with_sound


def render():
    here = root / "r118"

    def files(*names):
        return "\n".join((here / name).read_text() for name in names)

    results = files("results/events.txt", "results/detached.txt", "results/link.txt")
    results += "\n" + files(
        "results/arm.txt", "results/bench.txt", "results/faults.txt"
    )
    page = files("index.html")
    for marker, content in [
        ("source", escape(files("reed.lua"))),
        ("style", files("style.css")),
        ("evidence", escape(results)),
        (
            "credits",
            escape(
                "miniMIDI APC Live, Sequencer, Patchbay and Lua Runtime\n"
                + files("../vendor/LUA-LICENSE.txt")
            ),
        ),
        ("engine", (root / "build-r118/console.js").read_text()),
        ("app", files("client.mjs", "serial.mjs", "app.js").replace("export ", "")),
    ]:
        page = page.replace(
            "<!--" + marker + "-->", content.replace("</script>", r"<\/script>")
        )
    (root / "dist").mkdir(exist_ok=True)
    (root / "dist/r118.html").write_text(with_sound(page))


if __name__ == "__main__":
    render()
