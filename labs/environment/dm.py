"""Direct technical questions between named miniMIDI Labs threads."""
import argparse
import json
import os
import re
import signal
from pathlib import Path

from websockets.sync.client import unix_connect
from websockets.exceptions import WebSocketException

ROOT = Path(os.environ.get("MINIMIDI_LABS", "/workspace/labs")).resolve()
HOME = Path(os.environ.get("CODEX_HOME", Path.home() / ".codex"))


def client(ws):
    seq = 0

    def call(method, **params):
        nonlocal seq
        seq += 1
        ws.send(json.dumps(dict(id=seq, method=method, params=params)) + "\n")
        for line in ws:
            reply = json.loads(line)
            if reply.get("id") != seq:
                continue
            if "error" in reply:
                raise RuntimeError(reply["error"]["message"])
            return reply["result"]
        raise RuntimeError("Server disconnected")

    call("initialize", clientInfo=dict(name="minimidi_dm", version="1.0"),
         capabilities=dict(experimentalApi=True))
    ws.send('{"method":"initialized"}\n')
    return call


def directory(call):
    seats = {}
    cursor = None
    while True:
        page = call("thread/list", limit=100, archived=False,
                    sourceKinds=["vscode", "cli"], cursor=cursor)
        for t in page["data"]:
            name = (t.get("name") or "").lower()
            if not re.fullmatch("[a-z0-9][a-z0-9-]*", name):
                continue
            folder = {"coordinator": "probe-hub", "lua": "lua-runtime"}.get(name, name)
            path = Path(t["cwd"]).resolve()
            if path not in (ROOT / folder, ROOT / folder / "labs"):
                continue
            seats.setdefault(name, {})[t["id"]] = path
        cursor = page.get("nextCursor")
        if not cursor:
            return seats


def deliver(call, seats, name, message, check=False):
    sender = next((k for k, ids in seats.items()
                   if os.getenv("CODEX_THREAD_ID") in ids and len(ids) == 1), None)
    if not sender or sender == name or len(seats.get(name, {})) != 1:
        raise ValueError("Require unique named Labs sender and recipient, in different sessions")
    uid, path = next(iter(seats[name].items()))

    def verify(t):
        if (t["id"] != uid or Path(t["cwd"]).resolve() != path or
                (t.get("name") or "").lower() != name):
            raise ValueError("Recipient changed. Check the directory again.")
        return t["status"]["type"]

    state = verify(call("thread/read", threadId=uid, includeTurns=False)["thread"])
    if check:
        return f"{sender} -> {name} ({state}) · no message sent"
    if not message.strip():
        raise ValueError("Empty message")
    if state == "notLoaded":
        state = verify(call("thread/resume", threadId=uid, cwd=str(path))["thread"])
    text = (f"Internal Labs consultation from {sender} to {name}. "
            "No new round, work changes or hardware access authorized. "
            f'If asked, reply once with minimidi-dm {sender} "answer".\n{message}')
    params = dict(threadId=uid, input=[dict(type="text", text=text)])
    if state == "idle":
        receipt = call("turn/start", **params)["turn"]["id"]
    elif state == "active":
        t = call("thread/read", threadId=uid, includeTurns=True)["thread"]
        if verify(t) != "active" or not t["turns"] or t["turns"][-1]["status"] != "inProgress":
            raise ValueError("Active turn changed. Check status again.")
        receipt = call("turn/steer", expectedTurnId=t["turns"][-1]["id"], **params)["turnId"]
    else:
        raise ValueError(f"Cannot contact {name} in state {state}")
    return f"{sender} -> {name} · accepted by server · turn {receipt}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="verify a recipient without waking it")
    parser.add_argument("recipient", nargs="?")
    parser.add_argument("message", nargs="?")
    args = parser.parse_args()
    if args.check and (not args.recipient or args.message) or (
            not args.check and args.recipient and not args.message):
        parser.error('Use no arguments, --check NAME, or NAME "message"')
    def timeout(*_):
        raise TimeoutError("Timed out communicating with the local server")

    signal.signal(signal.SIGALRM, timeout)
    signal.alarm(30)
    socket = HOME / "app-server-control/app-server-control.sock"
    with unix_connect(str(socket), uri="ws://localhost/", proxy=None, open_timeout=4,
                      close_timeout=1, max_size=96*1024*1024) as ws:
        call = client(ws)
        seats = directory(call)
        if args.recipient:
            print(deliver(call, seats, args.recipient, args.message, args.check))
        else:
            for name, ids in sorted(seats.items()):
                print(name if len(ids) == 1 else name + " (ambiguous, blocked)")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, RuntimeError, OSError, WebSocketException) as error:
        raise SystemExit(f"{error}. Check delivery before retrying.")
