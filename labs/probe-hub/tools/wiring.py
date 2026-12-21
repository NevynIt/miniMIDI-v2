"""Bundle the R9 wiring editor with its own vector drawings and sample wiring."""

import argparse
import base64
import json
from pathlib import Path
import re
from tempfile import NamedTemporaryFile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

LAB = Path(__file__).resolve().parents[1]
SOURCE = LAB / "wiring"
GALLERY = "https://nevynit.github.io/miniMIDI-v2/"


def read(name):
    return (SOURCE / name).read_text(encoding="utf-8")


def inline_json(value):
    # The same representation works in the data script and the backup template.
    return json.dumps(value, ensure_ascii=False, separators=(",", ":")).replace(
        "<", r"\u003c"
    ).replace("&", r"\u0026")


def render_map():
    contacts = json.loads(read("art/contacts.json"))
    drawings = {
        key: read(f"art/{key}.svg")
        for key in ("panel", "labels", "overlay", "leads", "top")
    }
    drawings.update(contacts)

    def image(match):
        data = drawings[match[1]].encode("utf-8")
        return "data:image/svg+xml;base64," + base64.b64encode(data).decode("ascii")

    return re.sub(r"@@svg:(\w+)@@", image, read("map.svg.in"))


def render_explorer(*, standalone=False):
    model = json.loads(read("model.json"))
    for name in ("lines", "groups", "pins", "routes"):
        model[name] = json.loads(read(name + ".json"))
    parts = {
        "license": (LAB.parents[1] / "LICENSE").read_text(encoding="utf-8"),
        "map": render_map(),
        "styles": read("styles.css"),
        "example": inline_json(json.loads(read("example.json"))),
        "model": inline_json(model),
        "sound": (LAB / "tools/preview.js").read_text(encoding="utf-8"),
        "app": read("app.js"),
    }
    if any("</script" in parts[key].lower() for key in ("sound", "app")):
        raise ValueError("Inline script contains a closing script tag")
    page = read("page.html.in")
    if standalone:
        page = page.replace('href="/minimidi"', f'href="{GALLERY}"')
    return re.sub(r"@@(\w+)@@", lambda m: parts[m[1]], page)


def write_explorer(output, *, standalone=False):
    data = render_explorer(standalone=standalone).encode("utf-8")
    if not output.is_file() or output.read_bytes() != data:
        output.parent.mkdir(exist_ok=True, parents=True)
        with NamedTemporaryFile(dir=output.parent, delete=False) as pending:
            pending.write(data)
        tmp = Path(pending.name)
        tmp.chmod(0o644)
        tmp.replace(output)
    return output


def gitlab_bundle(output):
    """Package only the public page, licence and job for a separate project."""
    files = {
        ".gitlab-ci.yml": read("gitlab-ci.yml"),
        "public/index.html": render_explorer(standalone=True),
        "public/LICENSE": (LAB.parents[1] / "LICENSE").read_text(encoding="utf-8"),
    }
    output.parent.mkdir(exist_ok=True, parents=True)
    with ZipFile(output, "w") as archive:
        for name, body in files.items():
            entry = ZipInfo(name)
            entry.external_attr = 0o100644 << 16
            archive.writestr(entry, body, compress_type=ZIP_DEFLATED)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--standalone", action="store_true",
                      help="Return to the public gallery from an independent site")
    mode.add_argument("--gitlab", action="store_true",
                      help="Write a ZIP for a separate GitLab Pages project")
    args = parser.parse_args()
    if args.gitlab:
        gitlab_bundle(args.output)
    else:
        write_explorer(args.output, standalone=args.standalone)
