"""Bundle the same digital player and the portable APC adapter for offline use."""

import sys
from base64 import b64encode
from html import escape
from io import BytesIO
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

here = Path(__file__).resolve().parent
root = here.parent
sys.path.insert(0, str(root / "tools"))
from sound import with_sound


def download(data):
    return "data:application/octet-stream;base64," + b64encode(data).decode("ascii")


def kit():
    contents = BytesIO()
    files = (
        "gesture.hpp",
        "knobs.hpp",
        "learned.hpp",
        "travel.hpp",
        "r107.patch",
        "turns.lua",
        "transport.hpp",
        "HANDOFF.md",
        "results/turns.csv",
        "results/trace.csv",
        "results/report.txt",
        "results/close.txt",
        "results/sizes.txt",
        "results/console.txt",
        "results/wasm.txt",
    )
    with ZipFile(contents, "w") as archive:
        for name in (*files, "LICENSE"):
            path = root.parent.parent / name if name == "LICENSE" else here / name
            info = ZipInfo(name, (2026, 12, 22, 0, 0, 0))
            archive.writestr(info, path.read_bytes(), compress_type=ZIP_DEFLATED)
    return contents.getvalue()


def render():
    page = (here / "index.html").read_text()
    reports = ["report", "wasm", "close", "sizes", "console"]
    evidence = "\n".join(
        (here / "results" / (name + ".txt")).read_text() for name in reports
    )
    for key, text in (
        ("style", (here / "style.css").read_text()),
        ("header", download((here / "learned.hpp").read_bytes())),
        ("trace", download((here / "results/trace.csv").read_bytes())),
        ("kit", download(kit())),
        ("license", escape((root.parent.parent / "LICENSE").read_text())),
        ("evidence", escape(evidence)),
        ("engine", (root / "build-r129/motion.js").read_text()),
        ("app", (here / "app.js").read_text()),
    ):
        marker = "<!--" + key + "-->"
        assert page.count(marker) == 1
        page = page.replace(marker, text.replace("</script>", r"<\/script>"))
    (root / "dist").mkdir(exist_ok=True)
    (root / "dist/r129.html").write_text(with_sound(page))


if __name__ == "__main__":
    render()
