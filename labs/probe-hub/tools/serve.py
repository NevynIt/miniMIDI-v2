"""Static workbench assets only. No hardware path, directory listings or API."""

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import mimetypes
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[1] / "web"


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        path = urlsplit(self.path).path
        if path == "/":
            path = "/index.html"
        if path not in (
            "/index.html",
            "/style.css",
            "/view.js",
            "/probe.js",
            "/probe.wasm",
        ):
            return self.send_error(404)
        data = (ROOT / path[1:]).read_bytes()
        self.send_response(200)
        self.send_header("Content-Type", mimetypes.guess_type(path)[0])
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-cache")
        self.send_header("Permissions-Policy", "usb=(), serial=()")
        self.end_headers()
        if self.command == "GET":
            self.wfile.write(data)

    do_HEAD = do_GET


ThreadingHTTPServer(("0.0.0.0", 8113), Handler).serve_forever()
