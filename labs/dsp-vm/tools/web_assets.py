"""Publish HTML only after its complete, versioned set of browser assets exists."""

import csv
import json
from base64 import b64encode
from hashlib import sha256
from pathlib import Path
from shutil import copyfile
from page_sound import with_sound


def streaming_takes():
    # Only numbers for the final 17-page trials. No media or library index.
    fields = ("blocks", "first", "max", "gaps", "at", "layers", "steals")
    takes = {}
    with Path("sampler/r14/results/rp2040.csv").open() as f:
        for row in csv.DictReader(f):
            if (
                row["session"] == "aligned"
                and row["rolling"] == "17"
                and row["split"] == "1"
            ):
                key = row["piece"] + row["keys"]
                take = {k: int(row[k]) for k in fields}
                if takes.setdefault(key, take) != take:
                    raise ValueError(f"Inconsistent measurements for {key}")
    return json.dumps(takes)


dist = Path("dist")
web = Path("web")
files = {p.name: p for p in web.iterdir() if p.is_file() and p.suffix != ".html"}
files.update({str(p): p for p in Path("examples").iterdir() if p.is_file()})
files.update({p.name: p for p in dist.glob("*.wasm")})
# Share the mMedia indexer and fixture writers. Never package a library or a build directory.
files["player.wasm"] = Path("build-sampler/player.wasm")
files["r17.js"] = Path("build-r17-web/full/labs/usb-descriptors/build/studio-sim/pico.js")
files["r18.js"] = Path("build-r18/r18.js")
files["r35.js"] = Path("build-r35/r35.js")
files["r64.js"] = Path("build-r64/r64.mjs")
files["r70.js"] = Path("build-r70/r70.mjs")
files["r76.wasm"] = Path("build-r76/r76.wasm")
files["preview-fm.js"] = Path("build-sound/fm.mjs")
for dataset in ("summary.csv", "links.csv"):
    files["r82-" + dataset] = Path("r82/results") / dataset
for dataset in ("render.csv", "arm.csv", "host.csv", "events.json"):
    files["r76-" + dataset] = Path("r76/results") / dataset
files["r70-assumptions.md"] = Path("r70/BUDGETS.md")
for dataset in ("capacity", "discovery", "swaps", "trace", "score", "arm"):
    files[f"r70-{dataset}.csv"] = Path(f"r70/results/{dataset}.csv")
for module in ("indexer.js", "samples.js"):
    files[module] = Path("../mmedia/src") / module

# Relative module imports, worklets, WASM and example data must all come from
# the same build, even on a phone that cached the previous patch bench.
digest = sha256()
for name, path in sorted(files.items()):
    digest.update(name.encode() + b"\0" + sha256(path.read_bytes()).digest())
version = "assets-" + digest.hexdigest()[:16]
for name, path in files.items():
    target = dist / version / name
    target.parent.mkdir(parents=True, exist_ok=True)
    if not target.exists():
        temp = target.with_name(target.name + ".tmp")
        copyfile(path, temp)
        temp.replace(target)
    # Keep the original paths for existing clients and native/WASM tests.
    if path != dist / name:
        (dist / name).parent.mkdir(parents=True, exist_ok=True)
        copyfile(path, dist / name)

for source in Path("artifacts").glob("dsp-vm-*.uf2"):
    target = dist / source
    target.parent.mkdir(parents=True, exist_ok=True)
    temp = target.with_suffix(".tmp")
    copyfile(source, temp)
    temp.replace(target)

# These pages are built from the committed evidence, even in a clean checkout.
# The offline figures normally use a desktop rendering kit. Serve local CSS here.
pages = {
    "sweep.html": Path("build-r05/Sweep.src.html"),
    "comparison.html": Path("build-r16/Comparison.src.html"),
    "voices.html": Path("build-r33/Voices.src.html"),
    "spread.html": Path("build-spread/Spread.html"),
    "undertow.html": Path("build-r27/undertow.web.html"),
}
pages.update({p.name: p for p in web.glob("*.html")})
# Preserve an existing local review and keep it out of clean gallery builds.
review = dist / "dsp-buffer-review.html"
if review.exists():
    pages[review.name] = review
for filename, page in pages.items():
    html = page.read_text().replace(
        '<link rel="stylesheet" href="kit.css" data-ve-kit>',
        '<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">'
        '<link rel="stylesheet" href="plots.css">',
    )
    if filename == "demos.html":
        takes = json.loads(Path("r76/results/events.json").read_text())
        take = next(x for x in takes if x["name"] == "handoff")
        html = html.replace("NIGHT_HANDOFF", json.dumps(take, separators=(",", ":")))
    if filename == "pulse.html":
        pulse = Path("build-r128")
        html = (html.replace("R128_STYLE", (web/"style.css").read_text() + (web/"pulse.css").read_text())
                .replace("R128_WASM", b64encode((pulse/"pulse.wasm").read_bytes()).decode())
                .replace("R128_LICENSE", (pulse/"labs/mmedia/r98/stage/LICENSE.TXT").read_text())
                .replace("R128_SCRIPT", (web/"pulse.js").read_text()))
    if filename == "atlas.html":
        atlas = Path("build-r132")
        # Ship just the timing of the two measured Alpha performances.
        r133 = Path("r133/results")
        changes = list(csv.DictReader((r133 / "changes.csv").read_text().splitlines()))
        takes = {s["take"]: s for s in csv.DictReader((r133 / "shows.csv").read_text().splitlines())}
        comparison = []
        for label in ("mid1", "wide1"):
            commits = [[int(c[k]) for k in ("tick", "id", "k")] for c in changes
                       if c["take"] == label and int(c["tick"])]
            assert len(commits) == 131
            comparison.append(dict(events=commits, hash=int(takes[label]["hash"], 16)))
        html = (html.replace("R132_STYLE", (web/"style.css").read_text() + (web/"atlas.css").read_text())
                .replace("R132_WASM", b64encode((atlas/"atlas.wasm").read_bytes()).decode())
                .replace("R132_VOLUME", b64encode((atlas/"ATLAS.FAT").read_bytes()).decode())
                .replace("R133_TIMES", json.dumps(comparison, separators=(",", ":")))
                .replace("R132_SCRIPT", (web/"atlas.js").read_text()))
    if filename == "octave.html":
        license_file = Path("build-r119/labs/mmedia/r98/stage/LICENSE.TXT")
        with Path("r119/results/placement.csv").open() as f:
            links = "".join(
                f'<tr><th scope="row">{row["board"]} · {row["core"]}</th>'
                f'<td>{int(row["flash_B"]):,}</td><td>{int(row["main_sram_through_bss_B"]):,}</td>'
                f'<td>{int(row["after_2KiB_heap_B"]):,}</td></tr>'
                for row in csv.DictReader(f)
            )
        html = (html.replace("R119_STYLE", (web/"style.css").read_text() + (web/"octave.css").read_text())
                .replace("R119_WASM", b64encode(Path("build-r119/r119.wasm").read_bytes()).decode())
                .replace("R119_LINKS", links)
                .replace("R119_LICENSE", license_file.read_text())
                .replace("R119_SCRIPT", (web/"octave.js").read_text()))
    if filename == "reed.html":
        # A single downloadable page, including the actual instrument and the
        # two public NIGHT 8 images. File previews require no fetch or disk API.
        html = (html.replace("R99_STYLE", (web/"style.css").read_text() + (web/"reed.css").read_text())
                .replace("R99_WASM", b64encode(Path("build-r99/r99.wasm").read_bytes()).decode())
                .replace("R99_LICENSE", Path("build-r99/bank/stage/LICENSE.TXT").read_text())
                .replace("R99_PROCESSOR", (web/"reed-processor.js").read_text())
                .replace("R99_SCRIPT", (web/"reed.js").read_text()))
    if filename == "night.html":
        results = Path("r76/results")
        takes = json.loads((results / "events.json").read_text())
        with (results / "render.csv").open() as f:
            for record, take in zip(csv.DictReader(f), takes, strict=True):
                assert record["score"] == take["name"]
                take.update(hash=record["hash"], peak=int(record["peak"]))
        html = html.replace("R76_INPUT", json.dumps(takes, separators=(",", ":")))
    if filename == "capacity.html":
        with Path("r70/results/score.csv").open() as f:
            html = html.replace("R70_SCORE", json.dumps(list(csv.DictReader(f))))
    if filename == "starter.html":
        results = Path("r64/results")
        with (results / "arm.csv").open() as f:
            arm = list(csv.DictReader(f))
        with (results / "host.csv").open() as f:
            host = {
                row["path"]: int(row["medianNs"])
                for row in csv.DictReader(f)
                if row["score"] == "chord" and row["block"] == "32"
            }
        with files["r82-summary.csv"].open() as f:
            yd = [
                {k: v if k in ("path", "scene", "hash") else int(v) for k, v in row.items()}
                for row in csv.DictReader(f) if int(row["notes"]) <= 16
            ]
        html = html.replace("R64_DATA", json.dumps(dict(arm=arm, host=host, yd=yd), separators=(",", ":")))
    if filename == "pool.html":
        timings = {}
        with Path("r36/results/stages.csv").open() as f:
            for row in csv.DictReader(f):
                group = timings.setdefault(row["bus"], {}).setdefault(row["stage"], {})
                group[row["image"]] = [float(row[k]) for k in ("medianUs", "p99Us", "maxUs")]
        html = html.replace("R36_DATA", json.dumps(timings))
    if filename == "native.html":
        results = Path("r17/results")
        takes = {}
        for record in csv.DictReader((results / "bench.csv").open()):
            if record["mode"] == "5":
                takes[record["voices"]] = [int(record[k]) for k in ("work", "slow", "late", "slots")]
        reads = [int(r["skipped"]) for r in csv.DictReader((results / "readiness.csv").open())]
        html = html.replace("R17_DATA", json.dumps(dict(takes=takes, missed=reads)))
    if filename == "streaming.html":
        html = html.replace("R14_TAKES", streaming_takes())
    if filename == "tide.html":
        # The hosted page doubles as a self-contained offline instrument.
        # The USB drive uses the same HTML without the embedded browser engine.
        wasm = Path("build-tide-web/tide.wasm")
        if not wasm.is_file():
            raise SystemExit("Build the browser instrument first with tools/tide.sh")
        html = html.replace(
            'id="engine"></script>',
            'id="engine">' + b64encode(wasm.read_bytes()).decode() + "</script>",
        )
        rack = (wasm.parent / "demo/TIDE.TXT").read_bytes()
        html = html.replace(
            'href="TIDE.TXT"',
            'href="data:text/plain;base64,' + b64encode(rack).decode() + '"',
        )
    html = with_sound(filename, html)
    for name in files:
        if name.endswith((".js", ".css")) or name.startswith(("r70-", "r76-", "r82-")):
            html = html.replace(f'"{name}"', f'"{version}/{name}"')
    temp = dist / (filename + ".tmp")
    temp.write_text(html)
    temp.replace(dist / filename)
(dist / "tracks.html").write_bytes(Path("r194/index.html").read_bytes())
(dist / "pulse213.html").write_bytes(Path("r213/pulse213.html").read_bytes())
(dist / "link234.html").write_bytes(Path("r234/link234.html").read_bytes())
(dist / "audit252.html").write_bytes(Path("r252/audit252.html").read_bytes())
(dist / "mix267.html").write_bytes(Path("r267/mix267.html").read_bytes())
(dist / "cv233.html").write_bytes(Path("r233/cv233.html").read_bytes())
(dist / "level251.html").write_bytes(Path("r251/level251.html").read_bytes())
(dist / "room265.html").write_bytes(Path("r265/room265.html").read_bytes())
(dist / "echo250.html").write_bytes(Path("r250/echo250.html").read_bytes())
(dist / "kit248.html").write_bytes(Path("r248/kit248.html").read_bytes())
(dist / "motion227.html").write_bytes(Path("r227/motion227.html").read_bytes())
(dist / "partials246.html").write_bytes(Path("r246/partials246.html").read_bytes())
(dist / "window266.html").write_bytes(Path("r266/window266.html").read_bytes())
(dist / "fm245.html").write_bytes(Path("r245/fm245.html").read_bytes())
(dist / "values224.html").write_bytes(Path("r224/values224.html").read_bytes())
(dist / "chord225.html").write_bytes(Path("r225/chord225.html").read_bytes())
(dist / "bank247.html").write_bytes(Path("r247/bank247.html").read_bytes())
(dist / "cursor230.html").write_bytes(Path("r230/cursor230.html").read_bytes())
(dist / "layers249.html").write_bytes(Path("r249/layers249.html").read_bytes())
(dist / "keys229.html").write_bytes(Path("r229/keys229.html").read_bytes())
(dist / "numeric208.html").write_bytes(Path("r208/numeric208.html").read_bytes())
print("Published", version)
