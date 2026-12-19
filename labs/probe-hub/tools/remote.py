"""Opt-in paired WebSocket. Static GETs never operate the bench."""

import asyncio
from collections import deque
import json
import os
from pathlib import Path
import secrets
import sys
import time

from aiohttp import web, WSMsgType
from serve import ASSETS, HEADERS, LAB

sys.path.insert(0, str(LAB / "host"))
from bench import PROBE, validate
from link import Error, discover

ORIGINS = {"https://ai.dweomyr.it", "http://127.0.0.1:8113", "http://localhost:8113"}
KEY = LAB / ".private" / "operator.key"
FRAME = Path("/reference/.webcam/latest.jpg")


def pairing_key():
    KEY.parent.mkdir(mode=0o700, exist_ok=True)
    if not KEY.exists():
        with os.fdopen(
            os.open(KEY, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600), "w"
        ) as f:
            f.write(secrets.token_urlsafe(18) + "\n")
    key = KEY.read_text().strip()
    if len(key) < 20 or KEY.stat().st_mode & 0o077:
        raise RuntimeError("Expected private operator key")
    return key


async def experiment(action):
    validate(action)
    # A short-lived local application owns the UART lock, including cleanup if
    # a browser disconnects. No request strings become a filename or command.
    p = await asyncio.create_subprocess_exec(
        sys.executable,
        str(LAB / "host" / "bench.py"),
        stdin=asyncio.subprocess.PIPE,
        stdout=asyncio.subprocess.PIPE,
    )
    out, _ = await p.communicate((action + "\n").encode())
    if p.returncode:
        return {"error": "Experiment incomplete. Check the probe."}
    return json.loads(out)


class Station:
    def __init__(self, key):
        self.key = key
        self.lock = asyncio.Lock()
        self.latest = {}
        self.ports = None
        self.last = 0
        self.failures = deque(maxlen=10)

    async def perform(self, action):
        try:
            validate(action)
        except Error:
            return {"error": "Unknown experiment"}
        if self.lock.locked() or time.monotonic() - self.last < 0.35:
            return {"error": "Bench busy. Try again shortly."}
        async with self.lock:
            self.last = time.monotonic()
            result = await experiment(action)
            for row in result.get("rows", []):
                if "devices" in row:
                    self.ports = {"at": row["at"], **row["devices"]}
                elif row["slot"] == 3 and ("error" in row or action == "check"):
                    self.ports = None
                # Don't publish the operator's display text.
                self.latest[row["slot"]] = {
                    k: v for k, v in row.items() if k != "output"
                }
            return result

    async def snapshot(self, request):
        now = time.time()
        try:
            age = now - FRAME.stat().st_mtime
        except OSError:
            age = -1
        present = any(
            d.serial == PROBE
            and d.path == "3-1"
            and d.kind == "hub"
            and len(d.ports) == 4
            for d in discover()
        )
        return web.json_response(
            {
                "probe": present,
                "camera": 0 <= age < 4,
                "now": round(now * 1000),
                "rows": list(self.latest.values()),
                "ports": self.ports if present else None,
            },
            headers=HEADERS,
        )

    async def socket(self, request):
        origins = request.headers.getall("Origin", [])
        if len(origins) != 1 or origins[0] not in ORIGINS or request.query_string:
            raise web.HTTPForbidden()
        now = time.monotonic()
        if len(self.failures) == 10 and now - self.failures[0] < 60:
            raise web.HTTPTooManyRequests()
        ws = web.WebSocketResponse(max_msg_size=150, heartbeat=25, compress=False)
        await ws.prepare(request)
        try:
            first = await ws.receive(timeout=8)
            if first.type != WSMsgType.TEXT or not secrets.compare_digest(
                first.data.encode(), self.key.encode()
            ):
                self.failures.append(time.monotonic())
                await ws.close(code=1008, message=b"Pairing failed")
                return ws
            await ws.send_json({"paired": True})
            while True:
                message = await ws.receive(timeout=1800)
                if message.type != WSMsgType.TEXT:
                    break
                await ws.send_json(await self.perform(message.data))
        except (asyncio.TimeoutError, ConnectionError):
            pass
        finally:
            await ws.close()
        return ws


async def asset(request):
    path = ASSETS.get(request.path)
    if not path:
        raise web.HTTPNotFound()
    return web.FileResponse(path, headers=HEADERS)


def make_app(station):
    app = web.Application(client_max_size=512)
    app.router.add_get("/observations.json", station.snapshot)
    app.router.add_get("/experiments", station.socket, allow_head=False)
    app.router.add_get("/{name:.*}", asset)
    return app


def run():
    print(f"Pair from {KEY}. Keep this file private.")
    web.run_app(
        make_app(Station(pairing_key())), host="0.0.0.0", port=8113, access_log=None
    )
