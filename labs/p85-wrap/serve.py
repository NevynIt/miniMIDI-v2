"""Local preview. Only the dedicated player and guide are served."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

base = Path(__file__).resolve().parent
prefix = '/minimidi/apc-emulator/p85-wrap/'


class Preview(BaseHTTPRequestHandler):
    def do_GET(self):
        path = urlsplit(self.path).path
        if path in ('/', prefix, prefix + 'index.html'):
            data, mime = (base / 'web/index.html').read_bytes(), 'text/html'
        elif path == '/minimidi':
            data, mime = (f'<!doctype html><meta charset="utf-8"><title>miniMIDI Labs</title>'
                          f'<h1>miniMIDI Labs</h1><p>Offline preview</p>'
                          f'<a href="{prefix}">P85 Wrap</a> · '
                          f'<a href="{prefix}README.md">Player guide</a>').encode(), 'text/html'
        elif path in ('/README.md', prefix + 'README.md'):
            data, mime = (base / 'README.md').read_bytes(), 'text/plain'
        else:
            return self.send_error(404)
        self.send_response(200)
        self.send_header('Content-Type', mime + '; charset=utf-8')
        self.send_header('Content-Length', str(len(data)))
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        self.wfile.write(data)


if __name__ == '__main__':
    ThreadingHTTPServer(('0.0.0.0', 8155), Preview).serve_forever()
