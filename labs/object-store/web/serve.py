"""Serve two static assets only. No device or control API."""
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

web=Path(__file__).resolve().parent
assets={'/':(web/'build/index.html','text/html; charset=utf-8'),'/mark.svg':(web/'mark.svg','image/svg+xml')}

class Lab(BaseHTTPRequestHandler):
    def do_GET(self):
        path=urlsplit(self.path).path
        if path not in assets:
            self.send_error(404)
            return
        file,mime=assets[path]
        body=file.read_bytes()
        self.send_response(200)
        self.send_header('Content-Type',mime)
        self.send_header('Content-Length',str(len(body)))
        self.send_header('Cache-Control','no-cache')
        self.send_header('X-Content-Type-Options','nosniff')
        self.send_header('Permissions-Policy','microphone=(),camera=(),midi=(),usb=(),serial=(),autoplay=()')
        self.send_header('Content-Security-Policy',"default-src 'none'; script-src 'unsafe-inline' 'wasm-unsafe-eval'; style-src 'unsafe-inline'; font-src data:; img-src 'self' data:; object-src 'none'; base-uri 'none'")
        self.end_headers()
        if self.command=='GET':
            self.wfile.write(body)
    do_HEAD=do_GET

if __name__=='__main__':
    assert all(f.is_file() for f,_ in assets.values()),'Build the demo first'
    ThreadingHTTPServer(('0.0.0.0',8105),Lab).serve_forever()
