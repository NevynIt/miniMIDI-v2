"""Static, read-only workbench. Evaluate the pinned evidence once at startup."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from itertools import product
import json
import gzip
from preview import sampler
from pathlib import Path
from urllib.parse import urlsplit

from fit import Patch, assess, failures, jobs, storage, TAKES


def models():
    traces, base = jobs()
    cases = {}
    for long, fitted, speed, swap in product((0, 1), (0, 1), (10, 20, 40), (0, 1)):
        patch = Patch(bool(long), bool(fitted), speed, swap=bool(swap))
        case = cases[f"{long}-{fitted}-{speed}-{swap}"] = {}
        for board, trace in traces.items():
            limits, late = assess(board, trace, base, patch)
            case[board] = dict(limits=limits, late=late, blocked=failures(limits))
    return dict(cases=cases, storage=storage(), boards=TAKES)


def serve():
    root = Path(__file__).with_name("web")
    assets = {"/" + name: (mime, (root / name).read_bytes()) for name, mime in
              [("index.html", "text/html"), ("style.css", "text/css"), ("app.js", "text/javascript")]}
    assets["/sound.js"] = ("text/javascript", (root/"sound.js").read_bytes())
    assets["/sampler.pcm"] = ("application/octet-stream", sampler())
    assets["/switchback.pcm"] = ("application/octet-stream", gzip.decompress((root/"switchback.pcm.gz").read_bytes()))
    recovery = root.parents[1] / "r40"
    for name, mime in [("r40.html", "text/html"), ("r40.js", "text/javascript"),
                       ("results/cases.json", "application/json")]:
        assets["/" + name] = (mime, (recovery / name).read_bytes())
    for name, mime in [("r41.html", "text/html"), ("r41.js", "text/javascript"),
                       ("results/times.json", "application/json"),
                       ("full/results/times.json", "application/json")]:
        assets["/" + name] = (mime, (root.parents[1] / "r41" / name).read_bytes())
    assets["/uart.json"] = ("application/json", (root.parents[1] / "r73/results/times.json").read_bytes())
    for name,mime in [("r44.html","text/html"),("r44.js","text/javascript"),("results/r44.json","application/json")]:
        assets["/"+name]=(mime,(root.parents[1]/"r44"/name).read_bytes())
    from runpy import run_path
    halo = root.parents[1] / "r104"
    bars = run_path(str(halo / "verify.py"))["project"]()
    page = (halo / "r104.html").read_text().replace("/*take*/[]", json.dumps(bars))
    assets["/r104.html"] = ("text/html", page.encode())
    gaps = root.parents[1] / "r126"
    assets["/r126.html"] = ("text/html", (gaps / "r126.html").read_bytes())
    assets["/gaps.wasm"] = ("application/wasm", (gaps / "results/gaps.wasm").read_bytes())
    assets["/r137.html"] = ("text/html", (root.parents[1] / "r137/r137.html").read_bytes())
    quartet = root.parents[1] / "r144"
    for name,mime in [("r144.html","text/html"),("r144.js","text/javascript")]:
        assets["/"+name]=(mime,(quartet/name).read_bytes())
    assets["/quartet.wasm"]=("application/wasm",(quartet/"results/quartet.wasm").read_bytes())
    assets["/bios216.c"]=("text/plain",(root.parents[1]/"r216/bios.c").read_bytes())
    for name,mime in [("r216.html","text/html"),("bios216.wasm","application/wasm")]:
        assets["/"+name]=(mime,(root.parents[1]/"r216"/name).read_bytes())
    assets["/r281.html"]=("text/html",(root.parents[1]/"r281/r281.html").read_bytes())
    assets["/trace281.json"]=("application/json",(root.parents[1]/"r281/trace.json").read_bytes())
    assets["/r254.html"]=("text/html",(root.parents[1]/"r254/r254.html").read_bytes())
    assets["/trace254.json"]=("application/json",(root.parents[1]/"r254/trace.json").read_bytes())
    for name,mime in [("r205.html","text/html"),("boot205.wasm","application/wasm"),("boot205.c","text/plain")]:
        assets["/"+name]=(mime,(root.parents[1]/"r205"/name).read_bytes())
    assets["/r255.html"]=("text/html",(root.parents[1]/"r255/r255.html").read_bytes())
    assets["/trace255.json"]=("application/json",(root.parents[1]/"r255/trace.json").read_bytes())
    for name,mime in [("r253.html","text/html"),("allocator.mjs","text/javascript"),("images.mjs","text/javascript")]:
        assets["/"+name]=(mime,(root.parents[1]/"r253"/name).read_bytes())
    assets["/r236.html"]=("text/html",(root.parents[1]/"r236/r236.html").read_bytes())
    assets["/trace236.json"]=("application/json",(root.parents[1]/"r236/golden.json").read_bytes())
    for name,mime in [("r217.html","text/html"),("tree217.wasm","application/wasm")]:
        assets["/"+name]=(mime,(root.parents[1]/"r217"/name).read_bytes())
    for name,mime in [("r212.html","text/html"),("compiler.mjs","text/javascript")]:
        assets["/"+name]=(mime,(root.parents[1]/"r212"/name).read_bytes())
    assets["/"] = assets["/index.html"]
    assets["/models.json"] = ("application/json", json.dumps(models()).encode())

    class Handler(BaseHTTPRequestHandler):
        def do_HEAD(self):
            asset = assets.get(urlsplit(self.path).path)
            if not asset:
                self.send_error(404)
                return
            mime, data = asset
            self.send_response(200)
            self.send_header("Content-Type", mime + "; charset=utf-8")
            self.send_header("Content-Length", str(len(data)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            if self.command == "GET":
                self.wfile.write(data)

        do_GET = do_HEAD

    ThreadingHTTPServer(("0.0.0.0", 8102), Handler).serve_forever()


if __name__ == "__main__":
    serve()
