"""Local USB workbench. Serves only lab assets and a bounded set of bench actions."""

import argparse
import json
import mimetypes
import re
import subprocess
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

from pages import EXAMPLES, content
from capture import capture
from console import Console
from run import ROOT, run

from studio import AUDIO, PCM, midi, route, voice

FILES = {
    "/q04/": "r277/trace.html",
    "/q03/": "r276/trace.html",
    "/q03/profile.json": "r276/profile.json",
    "/comm/": "r209/trace.html",
    "/circuit/": "r198/site/index.html",
    "/circuit/index.html": "r198/site/index.html",
    "/circuit/controller.html": "r198/site/controller.html",
    "/circuit/exchange.html": "r198/site/exchange.html",
    "/": "web/index.html",
    "/sound.js": "web/sound.js",
    "/music.js": "web/music.js",
    "/miniMIDI-Studio.html": "artifacts/miniMIDI-Studio.html",
    "/duet.wav": "artifacts/duet.wav",
    **EXAMPLES,
    **{"/audio/" + name: "web/audio/" + name for name in (
        "afterglow.mp3", "r112.mp3", "glass.wav", "solo.wav", *(f"set{i}.mp3" for i in range(6))
    )},
    "/covers.js": "studio/covers.js",
    "/solo.js": "web/solo.js",
    "/solo-core.js": "build/r88/wasm/model.js",
    "/solo.htm": "r88/START.HTM",
    "/solo-sizes.json": "r88/results/sizes.json",
    "/studio-solo-pico.uf2": "artifacts/miniMIDI-Studio-Solo-pico.uf2",
    "/studio-solo-pico2.uf2": "artifacts/miniMIDI-Studio-Solo-pico2.uf2",
    "/weact.js": "web/weact.js",
    "/miniMIDI-WeAct-Studio.uf2": "artifacts/miniMIDI-WeAct-Studio.uf2",
    "/miniMIDI-WeAct-Studio.zip": "artifacts/miniMIDI-WeAct-Studio.zip",
    "/upload.py": "r80/upload.py",
    "/WeAct.md": "r80/README.md",
    "/studio-pico.uf2": "artifacts/miniMIDI-studio-pico.uf2",
    "/studio-pico2.uf2": "artifacts/miniMIDI-studio-pico2.uf2",
    "/Studio.html": "artifacts/Studio.html",
    "/studio/": "build/studio/START.HTM",
    **{
        "/studio/" + name: "build/studio/" + name
        for name in (
            "START.HTM",
            "SYNTH.HTM",
            "SEQ.HTM",
            "LUA.HTM",
            "PATCH.HTM",
            "APC.HTM",
            "KNOBS.PDF",
            "SHOW.LUA",
            "BAND.TXT",
            "GLASS.TXT",
            "AFTER.MMS",
            "HARMONY.DSP",
            "NOTICE.TXT",
        )
    },
    "/ensemble-pico.uf2": "artifacts/miniMIDI-ensemble-pico.uf2",
    "/ensemble-pico2.uf2": "artifacts/miniMIDI-ensemble-pico2.uf2",
    "/First-Light.html": "artifacts/First-Light.html",
    "/first-light.mp3": "artifacts/first-light.mp3",
    "/ensemble/": "build/ensemble/START.HTM",
    **{
        "/ensemble/" + name: "build/ensemble/" + name
        for name in (
            "START.HTM",
            "SYNTH.HTM",
            "SEQ.HTM",
            "LUA.HTM",
            "PATCH.HTM",
            "BUILD.JS",
            "APC.HTM",
            "KNOBS.PDF",
            "SHOW.LUA",
            "BAND.TXT",
            "HARMONY.DSP",
            "NOTICE.TXT",
        )
    },
    "/apc.html": "artifacts/apc.html",
    "/app.js": "web/app.js",
    "/studio.js": "web/studio.js",
    "/style.css": "web/style.css",
    "/model.js": "build/model.js",
    "/capture.wav": "build/capture.wav",
    "/tones.wav": "artifacts/tones.wav",
    "/results.json": "artifacts/results.json",
    "/miniMIDI-rp2040-4x4.uf2": "artifacts/miniMIDI-rp2040-4x4.uf2",
    "/play.uf2": "artifacts/miniMIDI-play.uf2",
    "/pico-drive.zip": "artifacts/pico-drive.zip",
    "/six.uf2": "artifacts/miniMIDI-rp2040-six.uf2",
    "/dsp-vm-pico.zip": "artifacts/dsp-vm-pico.zip",
    "/studio.uf2": "artifacts/miniMIDI-rp2040-studio.uf2",
    "/studio.json": "artifacts/studio.json",
    "/studio.wav": "artifacts/studio.wav",
    "/demo.wav": "artifacts/demo.wav",
}
COMMAND = re.compile(
    r"quiet|clear|patch [0-7] [1-6]|(?:loop|echo|engine) [01]|tones [0-9]{1,2}|tone [1-4] [0-9]{2,5}|depth (?:[2-9]|1[0-2])"
)
lock = threading.Lock()
phrase = None
monitor = None


def stop(proc):
    if proc and proc.poll() is None:
        proc.kill()
        proc.wait(timeout=2)


def play_phrase(board):
    global phrase
    stop(phrase)
    with tempfile.TemporaryFile(dir=ROOT / "build") as source:
        source.write(route(voice()))
        source.seek(0)
        phrase = subprocess.Popen(["aplay", "-D", board["pcm"], *AUDIO], stdin=source)
        threading.Thread(target=phrase.wait, daemon=True).start()


def board_info(c):
    info = dict(c.board)
    path = Path("/sys/bus/usb/devices") / info["port"]
    info["bytes"] = list((path / "descriptors").read_bytes())
    info["ports"] = subprocess.check_output(["amidi", "-l"], text=True, timeout=3).splitlines()
    info["ports"] = [
        line.strip()
        for line in info["ports"]
        if re.search(r"\s" + re.escape(info["pcm"]) + r"(?:,\d+)?\s", line)
    ]
    return info


def action(payload, progress=None):
    name = payload.get("action")
    if name == "run":
        depth = payload.get("depth")
        if type(depth) != int or not 2 <= depth <= 12:
            raise ValueError("Invalid queue depth")
        return run(
            seconds=5,
            depth=depth,
            period=48,
            periods=32,
            load1=900 if payload.get("dsp") is True else 0,
            progress=progress,
        )
    with Console() as c:
        if name == "connect":
            return {"board": board_info(c), "status": c.send("status")}
        if name in ("note", "phrase"):
            s = c.send("status")
            if not s.get("studio") or s["channels"] != 4:
                raise ValueError("Requires the 4×4 instrument firmware")
            mask, cable = s["studio"][:2]
            if name == "note":
                if not mask & 1 or payload.get("cable") != cable:
                    raise ValueError("Select the active Keys cable")
                midi(c.board, cable, payload.get("pitches"), payload.get("on"), channel=16)
            else:
                if not mask & 6:
                    raise ValueError("Enable Robot voice or Reverb first")
                if s["streams"] & 2:
                    raise ValueError("Stop existing playback first")
                play_phrase(c.board)
            return {"ok": True}
        if name == "capture":
            return capture(c, ROOT / "build/capture.wav")
        if name == "command":
            cmd = payload.get("command")
            if not isinstance(cmd, str) or not COMMAND.fullmatch(cmd):
                raise ValueError("Unknown console command")
            if cmd == "quiet":
                stop(phrase)
                stop(monitor)
            c.send(cmd)
        elif name != "status":
            raise ValueError("Unknown action")
        return c.send("status")


class Handler(BaseHTTPRequestHandler):
    def listen(self):
        global monitor
        # Release the command lock before streaming so MIDI, CDC and playback
        # remain available. Never record the system's default capture device.
        with lock, Console() as c:
            s = c.send("status")
            if not s.get("studio") or s["channels"] != 4:
                raise ValueError("Requires the 4×4 instrument firmware")
            if s["streams"] & 1 or (monitor and monitor.poll() is None):
                raise ValueError("Capture is busy. Close other audio apps first.")
            proc = monitor = subprocess.Popen(
                ["arecord", "-D", c.board["pcm"], *PCM, "--period-size=480", "--buffer-size=3840"],
                stdout=subprocess.PIPE,
            )
        try:
            self.send_response(200)
            self.send_header("Content-Type", "application/octet-stream")
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            while chunk := proc.stdout.read(480 * 8):
                self.wfile.write(chunk)
        except (BrokenPipeError, ConnectionResetError):
            pass
        finally:
            stop(proc)
            proc.stdout.close()

    def reply(self, status, data, mime="application/json"):
        if not isinstance(data, bytes):
            data = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(data)

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        path = FILES.get(urlparse(self.path).path)
        if path and (ROOT / path).is_file():
            self.reply(
                200,
                content(path),
                mimetypes.guess_type(path)[0] or "application/octet-stream",
            )
        else:
            self.reply(404, {"error": "No such asset"})

    def do_POST(self):
        if self.path != "/api" or self.server.offline:
            return self.reply(403, {"error": "Live bench disabled"})
        host = self.headers.get("Host", "")
        if (
            not re.fullmatch(r"(?:localhost|127\.0\.0\.1)(?::[0-9]+)?", host)
            or self.headers.get("Origin") not in ("http://" + host, "https://" + host)
            or self.headers.get("Content-Type") != "application/json"
        ):
            return self.reply(403, {"error": "Use the lab on localhost or a loopback tunnel"})
        try:
            self.connection.settimeout(4)
            n = int(self.headers.get("Content-Length", "0"))
            if not 0 < n < 512:
                raise ValueError("Invalid request length")
            payload = json.loads(self.rfile.read(n))
            if not isinstance(payload, dict):
                raise TypeError("Missing action")
            if payload.get("action") == "listen":
                return self.listen()
        except (TypeError, ValueError, OSError, subprocess.SubprocessError) as e:
            return self.reply(400, {"error": str(e)})
        if not lock.acquire(timeout=0.25):
            return self.reply(409, {"error": "The bench is busy"})
        try:
            if payload.get("action") == "run":
                self.send_response(200)
                self.send_header("Content-Type", "application/x-ndjson")
                self.send_header("Cache-Control", "no-store")
                self.end_headers()

                def stream(row):
                    self.wfile.write((json.dumps(row) + "\n").encode())
                    self.wfile.flush()

                try:
                    result = action(payload, stream)
                    stream({"result": result})
                except (BrokenPipeError, ConnectionResetError):
                    return
                except (TypeError, ValueError, OSError, subprocess.SubprocessError) as e:
                    stream({"error": str(e)})
            else:
                self.reply(200, action(payload))
        except (TypeError, ValueError, OSError, subprocess.SubprocessError) as e:
            self.reply(400, {"error": str(e)})
        finally:
            lock.release()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--offline", action="store_true")
    parser.add_argument("--port", type=int, default=8111)
    parser.add_argument(
        "--bind", default="0.0.0.0" if Path("/.dockerenv").exists() else "127.0.0.1"
    )
    args = parser.parse_args()
    httpd = ThreadingHTTPServer((args.bind, args.port), Handler)
    httpd.offline = args.offline
    print("miniMIDI workbench on port", args.port, flush=True)
    httpd.serve_forever()
