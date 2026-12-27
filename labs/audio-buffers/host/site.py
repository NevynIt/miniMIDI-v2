"""Pack the offline listening bench or serve its static files on 8104."""

import base64
import csv
import gzip
from hashlib import sha256
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import sys
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/site"
RESULTS = ROOT / "docs/results"
WEB = ROOT / "web"


def build():
    sys.path.insert(0, str(ROOT / "r37"))
    from web import assets

    takes = json.loads((RESULTS / "r02.json").read_text())["takes"]
    groups = {}
    for run in takes:
        m = run["metrics"]
        b = run["boards"]["B"]
        key = f'{m["lead"]}-{int(run["stress"])}'
        group = groups.setdefault(
            key,
            dict(
                count=0,
                worst=0,
                misses=b["tx_late"],
                spikes=b.get("spikes", 0),
                wet=m["different_frames"]["echo"],
                dry_delay=m["note_to_dry_frames"],
                wet_delay=m["note_to_echo_frames"],
                releases=b["off"],
                digest=run["pcm_sha256"],
            ),
        )
        assert group["digest"] == run["pcm_sha256"]
        group["count"] += 1
        group["worst"] = max(group["worst"], b["worst_us"])
    with (RESULTS / "score.csv").open() as f:
        score = [
            [int(row[k]) for k in ("slot", "status", "key", "velocity")]
            for row in csv.DictReader(f)
        ]
    data = json.dumps(dict(groups=groups, score=score))
    js = (WEB / "sound.js").read_text() + "\n" + (WEB / "voices.js").read_text()
    js += f"\nconst bench = {data};\n" + (WEB / "app.js").read_text()
    js += "\n" + assets(ROOT)
    lab = ROOT / "r67"
    record = lab / "results"
    replay = gzip.decompress((record / "replay.json.gz").read_bytes()).decode()
    captures = base64.b64encode((record / "captures.tar.xz").read_bytes()).decode()
    summary = json.loads((record / "summary.json").read_text())
    js += "\n;" + (lab / "view.js").read_text()
    js += f'\ngateReplay({replay},{json.dumps(summary)},"{captures}");\n'
    scope = ROOT / "r71"
    js += "\n;" + (scope / "view.js").read_text()
    js += "\nscopeReplay(" + (scope / "results/offline.json").read_text() + ");\n"
    rotation = ROOT / "r72"
    measurements = (rotation / "results/measurements.json").read_text()
    traces = (rotation / "results/traces.json").read_text()
    raw = base64.b64encode((rotation / "results/rotations.tar.xz").read_bytes()).decode()
    js += "\n;" + (rotation / "view.js").read_text()
    js += f'\nrotationReplay({measurements},{traces},"{raw}");\n'
    update = ROOT / "r42"
    record = update / "results"
    timings = json.loads((record / "references.json").read_text())
    timings["R42"] = json.loads((record / "times.json").read_text())
    control = (record / "control.json").read_text()
    js += "\n;" + (update / "view.js").read_text()
    js += f"\nupdateReplay({json.dumps(timings)},{control});\n"
    turn = ROOT / "r39"
    trials = (turn / "results/replay.json").read_text()
    shared = base64.b64encode((turn / "results/samples.tar.xz").read_bytes()).decode()
    js += "\n;" + (turn / "view.js").read_text()
    js += f'\nturnReplay({trials},"{shared}");\n'
    grouped = ROOT / "r81"
    maps = (grouped / "results/replay.json").read_text()
    packed = base64.b64encode((grouped / "results/bounded.tar.xz").read_bytes()).decode()
    js += "\n;" + (grouped / "view.js").read_text()
    js += f'\ngroupedReplay({maps},"{packed}");\n'
    loads = (grouped / "results/loads.json").read_text()
    suites = {
        tag: base64.b64encode((grouped / f"results/{tag}.tar.xz").read_bytes()).decode()
        for tag in ("stream", "trigger", "pilot", "repro", "withdrawal", "pad-rate", "pad-check", "aligned")
    }
    js += "\n;" + (grouped / "allocate.js").read_text()
    js += f"\nsustainedResults({loads},{json.dumps(suites)});\n"
    speaker = ROOT / "r97"
    runs = (speaker / "results/replay.json").read_text()
    mono = gzip.decompress((speaker / "results/bar.s16le.gz").read_bytes())
    phrase = base64.b64encode(mono).decode()
    js += "\n;" + (speaker / "view.js").read_text()
    sys.path.insert(0, str(ROOT))
    from r109.check import parse
    panel = ROOT / "r109"
    times = {}
    for trial in range(112, 116):
        take = parse((panel / f"results/{trial}.txt").read_text())
        times[trial] = [min(2000, take["A"]["lanes"][k]["good"]) for k in "ABC"]
    js += "\n;" + (panel / "view.js").read_text()
    rack = ROOT / "r120"
    js += "\n;" + (ROOT / "build/r120/web.js").read_text()
    js += "\n;" + (rack / "view.js").read_text()
    js += f'\nconst apcPhrase="{phrase}";\nspeakerReplay({runs},apcPhrase);\nrackReplay(apcPhrase,{json.dumps(times)});\n'
    endpoint = ROOT / "r219"
    rows = list(csv.reader((endpoint / "golden.csv").read_text().splitlines()))
    js += "\n;" + (endpoint / "view.js").read_text() + f"({json.dumps(rows)});\n"
    loopback = ROOT / "r278"
    stereo = [json.loads((loopback / f"lead{i}.json").read_text()) for i in (1,2)]
    js += "\n;" + (loopback / "view.js").read_text() + f"({json.dumps(stereo)});\n"
    interference = ROOT / "r275"
    samples275 = [json.loads(p.read_text()) for p in sorted(interference.glob("m??.json"))]
    js += "\n;" + (interference / "view.js").read_text() + f"({json.dumps(samples275)});\n"
    physical = ROOT / "r280"
    captures = [json.loads((physical / f"main{i}.json").read_text()) for i in range(1,5)]
    js += "\n;" + (physical / "view.js").read_text() + f"({json.dumps(captures)});\n"
    link_demo = ROOT / "r237"
    rows = list(csv.reader((link_demo / "golden.csv").read_text().splitlines()))
    js += "\n;" + (link_demo / "view.js").read_text() + f"({json.dumps(rows)});\n"
    memory = ROOT / "r207"
    trace = list(csv.reader((memory / "golden.csv").read_text().splitlines()))
    js += "\n;" + (memory / "view.js").read_text() + f"({json.dumps(trace)});\n"
    (OUT / "app.js").write_text(js)
    html = (WEB / "index.html").read_text()
    html = html.replace("  <!-- HEADER -->", (WEB / "header.html").read_text())
    html = html.replace("<!-- R37 -->", (ROOT / "r37/view.html").read_text())
    html = html.replace("<!-- R67 -->", (lab / "view.html").read_text())
    html = html.replace("<!-- R71 -->", (scope / "view.html").read_text())
    html = html.replace("<!-- R72 -->", (rotation / "view.html").read_text())
    html = html.replace("<!-- R42 -->", (update / "view.html").read_text())
    html = html.replace("<!-- R39 -->", (turn / "view.html").read_text())
    html = html.replace("<!-- R81 -->", (grouped / "view.html").read_text())
    html = html.replace("<!-- R97 -->", (speaker / "view.html").read_text())
    html = html.replace("<!-- R120 -->", (rack / "view.html").read_text())
    html = html.replace("<!-- R278 -->", (loopback / "view.html").read_text())
    html = html.replace("<!-- R275 -->", (interference / "view.html").read_text())
    html = html.replace("<!-- R280 -->", (physical / "view.html").read_text())
    html = html.replace("<!-- R237 -->", (link_demo / "view.html").read_text())
    html = html.replace("<!-- R219 -->", (endpoint / "view.html").read_text())
    html = html.replace("<!-- R207 -->", (memory / "view.html").read_text())
    html = html.replace("<!-- R109 -->", (panel / "view.html").read_text())
    # Use the same licensed fonts as Sequencer, including in the offline file.
    css = ""
    for name, weight in (("Space", "300 700"), ("Plex", "500")):
        fonts = ROOT.parent / "sequencer/web/fonts"
        font = base64.b64encode((fonts / f"{name}.woff2").read_bytes()).decode()
        license = (fonts / f"{name}-LICENSE.txt").read_text()
        css += f"/* {license} */\n@font-face{{font-family:{name};font-weight:{weight};src:url(data:font/woff2;base64,{font}) format('woff2')}}\n"
    css += (WEB / "style.css").read_text()
    css += (ROOT / "r37/view.css").read_text()
    css += (lab / "view.css").read_text()
    css += (scope / "view.css").read_text()
    css += (rotation / "view.css").read_text()
    css += (update / "view.css").read_text()
    css += (turn / "view.css").read_text()
    css += (grouped / "view.css").read_text()
    css += (speaker / "view.css").read_text()
    css += (rack / "view.css").read_text()
    css += (loopback / "view.css").read_text()
    css += (interference / "view.css").read_text()
    css += (physical / "view.css").read_text()
    css += (link_demo / "view.css").read_text()
    css += (endpoint / "view.css").read_text()
    css += (memory / "view.css").read_text()
    css += (panel / "view.css").read_text()
    css += (WEB / "sound.css").read_text()
    (OUT / "style.css").write_text(css)
    tape = (ROOT / "r15/results/tape.html").read_text()
    (OUT / "tape.html").write_text(tape)

    # A new replay must not reuse cached scripts or styles from an older build.
    # Keep the original template for the self-contained file below.
    hosted = html
    for name in ("style.css", "engine.js", "app.js"):
        version = sha256((OUT / name).read_bytes()).hexdigest()[:16]
        hosted = hosted.replace(f'"{name}"', f'"{name}?v={version}"')
    (OUT / "index.html").write_text(hosted)

    html = html.replace(
        '<link rel="stylesheet" href="style.css">', f"<style>{css}</style>"
    )
    for script in ("engine.js", "app.js"):
        js = (OUT / script).read_text()
        html = html.replace(
            f'<script src="{script}"></script>', f"<script>{js}</script>"
        )
    # Carry the standalone comparison along when the bench is opened offline.
    encoded = base64.b64encode(tape.encode()).decode()
    offline = f"""<script>
const tapeFile = new Blob([Uint8Array.from(atob('{encoded}'), c => c.charCodeAt(0))],
                          {{type:'text/html;charset=utf-8'}});
const tapeURL = URL.createObjectURL(tapeFile);
for (const link of document.querySelectorAll('a[href="tape.html"]')) link.href = tapeURL;
</script>"""
    html = html.replace("</body>", offline + "</body>")
    (OUT.parent / "Switchback.html").write_text(html)


class Site(BaseHTTPRequestHandler):
    def do_GET(self):
        path = urlsplit(self.path).path
        if path == "/":
            path = "/index.html"
        mime = {
            "/index.html": "text/html",
            "/tape.html": "text/html",
            "/style.css": "text/css",
            "/app.js": "text/javascript",
            "/engine.js": "text/javascript",
        }.get(path)
        if not mime:
            return self.send_error(404)
        data = (OUT / path[1:]).read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", mime + "; charset=utf-8")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-cache")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        if self.command == "GET":
            self.wfile.write(data)

    do_HEAD = do_GET


if __name__ == "__main__":
    if sys.argv[1:] == ["serve"]:
        ThreadingHTTPServer(("0.0.0.0", 8104), Site).serve_forever()
    else:
        build()
