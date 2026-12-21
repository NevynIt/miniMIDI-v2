"""Static workbench by default. Live experiments need an explicit local operator."""

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import argparse
import mimetypes
from pathlib import Path
from urllib.parse import urlsplit

if __package__:
    from .wiring import write_explorer
else:
    from wiring import write_explorer

LAB = Path(__file__).resolve().parents[1]
ASSETS = {
    "/" + name: LAB / "web" / name
    for name in (
        "index.html",
        "bench.css",
        "bench.js",
        "simulator.html",
        "inspector.html",
        "style.css",
        "view.js",
        "probe.js",
        "probe.wasm",
    )
}
ASSETS["/wiring-explorer.html"] = write_explorer(LAB / "build/wiring-explorer.html")
ASSETS["/"] = ASSETS["/index.html"]
ASSETS["/soak.json"] = LAB / "docs" / "results" / "soak.json"
for name in (
    "bench-map.html",
    "bench-power.pdf",
    "bench-harness.pdf",
    "bench-wires.csv",
    "bench-pinout.svg",
):
    ASSETS["/" + name] = LAB / "docs" / name

HEADERS = {
    "Cache-Control": "no-store",
    "X-Content-Type-Options": "nosniff",
    "Referrer-Policy": "no-referrer",
    "Permissions-Policy": "usb=(), serial=(), microphone=(), camera=(), midi=(), autoplay=()",
    "X-Frame-Options": "SAMEORIGIN",
}


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        path = urlsplit(self.path).path
        if path not in ASSETS:
            return self.send_error(404)
        item = ASSETS[path]
        data = item.read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", mimetypes.guess_type(item.name)[0])
        self.send_header("Content-Length", str(len(data)))
        for k, v in HEADERS.items():
            self.send_header(k, v)
        self.end_headers()
        if self.command == "GET":
            self.wfile.write(data)

    do_HEAD = do_GET


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--operator", action="store_true", help="Enable paired silent experiments"
    )
    args = parser.parse_args()
    if args.operator:
        from remote import run

        run()
    else:
        ThreadingHTTPServer(("0.0.0.0", 8113), Handler).serve_forever()
