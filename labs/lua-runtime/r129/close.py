"""Close a real Chromium tab during a native player's two-source sustain."""

import subprocess
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Event, Thread

from playwright.sync_api import expect, sync_playwright

stop = Path("/tmp/minimidi-watch-20261219/STOP")
done = Event()
out = []
# Local transport fixture, only one permitted gesture. No hardware commands.
client = b"""<button>Start take</button><output></output>
<script>
document.querySelector("button").onclick = async () => {
  const reply=await fetch("/take?14,-9,24");
  window.pipe=reply.body.getReader();
  const first=await pipe.read();
  document.querySelector("output").textContent=new TextDecoder().decode(first.value);
  await pipe.read();
};
</script>"""


class Session(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        if self.path == "/":
            self.send_response(200)
            self.send_header("Content-Type", "text/html")
            self.end_headers()
            self.wfile.write(client)
            return
        if self.path != "/take?14,-9,24" or stop.exists():
            self.send_error(404)
            return
        self.send_response(200)
        self.send_header("Content-Type", "text/plain")
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        with subprocess.Popen(
            ["build-r129/bridge"],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
        ) as native:
            native.stdin.write(self.path.split("?")[1] + "\n")
            native.stdin.flush()
            first = native.stdout.readline()
            assert first.startswith("Held")
            self.wfile.write(first.encode())
            self.wfile.flush()
            self.connection.settimeout(4)
            try:
                assert self.connection.recv(1) == b""
            except ConnectionResetError:
                pass
            native.stdin.close()
            assert native.wait(timeout=5) == 0
            out.append(first + native.stdout.read())
            done.set()


if stop.exists():
    raise SystemExit("STOP")
with ThreadingHTTPServer(("127.0.0.1", 0), Session) as server, sync_playwright() as pw:
    worker = Thread(target=server.serve_forever, daemon=True)
    worker.start()
    browser = pw.chromium.launch(args=["--no-sandbox", "--mute-audio"])
    page = browser.new_page()
    page.goto(f"http://127.0.0.1:{server.server_port}/")
    page.locator("button").click()
    expect(page.locator("output")).to_contain_text("draft open")
    page.wait_for_timeout(60)
    page.close()
    assert done.wait(timeout=6)
    browser.close()
    server.shutdown()
    worker.join()
    print(out[0], end="")
