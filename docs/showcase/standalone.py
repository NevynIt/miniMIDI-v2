"""Publish the reviewed Studio build and the standalone architecture explorer."""

import hashlib
from pathlib import Path
import re
import sys
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[2]
STUDIO = ROOT / "docs/showcase/demos/crossing-1.5/Studio-1.5.zip"
STUDIO_SHA256 = "d85705f47ce05483234b6e2d0962b051978bbcf5c71a110ad862fa55d605f466"
REPO = "https://github.com/NevynIt/miniMIDI-v2/blob/main/"


def publish_studio(out):
    with STUDIO.open("rb") as archive:
        if hashlib.file_digest(archive, "sha256").hexdigest() != STUDIO_SHA256:
            raise ValueError(f"Unexpected Studio build: {STUDIO.name}")

    dest = out / "crossing-1.5"
    dest.mkdir()
    with ZipFile(STUDIO) as archive:
        for original, published in (("Studio.html", "index.html"), ("Guide.html", "Guide.html")):
            html = archive.read(original).decode("utf-8")
            html = html.replace('href="/minimidi"', 'href="../"')
            html = html.replace('href="Studio.html"', 'href="./"')
            html = html.replace('href="Classic.html"', 'href="../studio/"')
            if published == "Guide.html":
                download = REPO.replace("/blob/", "/raw/") + STUDIO.relative_to(ROOT).as_posix()
                notices = '<a href="NOTICES.txt">Notices</a> · <a href="GPL-2.txt">GPL-2.0</a>'
                html = html.replace(
                    "</html>",
                    f'<p><a href="{download}">Download the offline build and source</a> · {notices}</p>\n</html>',
                )
            html = re.sub(r"(?m)^[ \t]+$", "", html)
            (dest / published).write_text(html, encoding="utf-8")
        for filename in ("GPL-2.txt", "LICENSE", "NOTICE.txt", "NOTICES.txt"):
            (dest / filename).write_bytes(archive.read(filename))


def publish_architecture(out):
    source = ROOT / "firmware/architecture/explorer.html"
    html = source.read_text(encoding="utf-8")
    html = html.replace('class="brand" href="README.md"', 'class="brand" href="../"')

    def documentation_link(match):
        path, fragment = match.groups()
        relative = (source.parent / path).resolve().relative_to(ROOT)
        return f'href="{REPO}{relative.as_posix()}{fragment or ""}"'

    html = re.sub(r'href="([^":#]+\.md)(#[^"]*)?"', documentation_link, html)
    dest = out / "firmware-architecture"
    dest.mkdir()
    (dest / "index.html").write_text(html, encoding="utf-8")


if __name__ == "__main__":
    output = Path(sys.argv[1])
    publish_studio(output)
    publish_architecture(output)
