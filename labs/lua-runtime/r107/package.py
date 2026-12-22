"""One offline APC player with the score, header and a reproducible source bundle."""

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


def exporter():
    package = BytesIO()
    sources = {
        "README.txt": (here / "export.txt").read_bytes(),
        "LICENSE": (root.parent.parent / "LICENSE").read_bytes(),
        "r07/afterglow.sqc": (root / "r07/afterglow.sqc").read_bytes(),
    }
    for file in (
        "export.lua",
        "adapter.inc",
        "afterglow.hpp",
        "attacks.csv",
        "r105.patch",
    ):
        sources["r107/" + file] = (here / file).read_bytes()
    with ZipFile(package, "w") as archive:
        for path, data in sources.items():
            entry = ZipInfo(path, (2026, 12, 21, 0, 0, 0))
            archive.writestr(entry, data, compress_type=ZIP_DEFLATED)
    return package.getvalue()


def render():
    page = (here / "index.html").read_text()
    reports = ["native", "wasm", "link", "console"]
    evidence = "\n".join(
        (here / "results" / (name + ".txt")).read_text() for name in reports
    )
    for key, text in (
        ("style", (here / "style.css").read_text()),
        ("headerFile", download((here / "afterglow.hpp").read_bytes())),
        ("attackFile", download((here / "attacks.csv").read_bytes())),
        ("exportFile", download(exporter())),
        ("license", escape((root.parent.parent / "LICENSE").read_text())),
        ("evidence", escape(evidence)),
        ("engine", (root / "build-r107/afterglow.js").read_text()),
        ("app", (here / "app.js").read_text()),
    ):
        marker = "<!--" + key + "-->"
        assert page.count(marker) == 1
        page = page.replace(marker, text.replace("</script>", r"<\/script>"))
    (root / "dist").mkdir(exist_ok=True)
    (root / "dist/r107.html").write_text(with_sound(page))


if __name__ == "__main__":
    render()
