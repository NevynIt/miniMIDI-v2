"""Serve only the Pocket release and a local Labs return page."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

web = Path(__file__).resolve().parent.parent / 'web/pocket'
prefix = '/minimidi/apc-emulator/pocket/'
apk = 'miniMIDI-Pocket-P85-R154.apk'


class Preview(BaseHTTPRequestHandler):
    def do_GET(self):
        path = urlsplit(self.path).path
        mime = 'text/html; charset=utf-8'
        if path in ('/', prefix.rstrip('/')):
            self.send_response(302)
            self.send_header('Location', prefix)
            self.end_headers()
            return
        if path in (prefix, prefix + 'index.html'):
            data = (web / 'index.html').read_bytes()
        elif path == prefix + apk:
            data = (web / apk).read_bytes()
            mime = 'application/vnd.android.package-archive'
        elif path == '/minimidi':
            data = ('<!doctype html><meta charset="utf-8"><title>miniMIDI Labs</title>'
                    '<h1>miniMIDI Labs</h1><p>Offline preview</p>'
                    f'<a href="{prefix}">Pocket</a>').encode()
        else:
            return self.send_error(404)
        self.send_response(200)
        self.send_header('Content-Type', mime)
        self.send_header('Content-Length', str(len(data)))
        self.send_header('Cache-Control', 'no-store')
        if path == prefix + apk:
            self.send_header('Content-Disposition', f'attachment; filename="{apk}"')
        self.end_headers()
        if self.command == 'GET':
            self.wfile.write(data)

    do_HEAD = do_GET


if __name__ == '__main__':
    ThreadingHTTPServer(('0.0.0.0', 8154), Preview).serve_forever()
