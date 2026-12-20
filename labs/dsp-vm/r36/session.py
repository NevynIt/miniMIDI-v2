"""R36 attended, RAM-only experiment. Without arguments this only checks local files."""

import datetime
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import time
from pathlib import Path

lab = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(lab / "r33"))
import board as b
import measure

variant = os.environ.get("R36_PINNED") == "1"
out = lab / ("build-r36-pinned" if variant else "build-r36")
image = "r36p" if variant else "r36"
pin = "858ce0d6e3d3ad0bc8bb74d7fe2845ddea3afbf4269776d4abd113c8c3a756c3"
if variant:
    pin = "f25d59209307ad22ef03c9ebf13c9aad381d524f888c4073db7922483df7be31"
helper = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"


def now():
    return datetime.datetime.now(datetime.UTC).isoformat()


def require():
    b.guard()
    b.check(
        __debug__
        and not b.STOP.is_symlink()
        and os.environ.get("R36_SLOT") == "729f7f37a00f",
        "unassigned",
    )
    lines = subprocess.check_output(
        ["python3", helper, "status"], text=True
    ).splitlines()
    b.check("Active R36 by dsp-vm (729f7f37a00f)" in lines, "inactive")
    b.check("0000:c8:00.0" in b.USB.resolve().parts, "path changed")


def local():
    b.BUILD = out
    b.RAM_SHA = {"trial": pin}
    uf = b.verify_ram("trial").read_bytes()
    image = b"".join(uf[i + 32 : i + 288] for i in range(0, len(uf), 512))
    sp, reset = struct.unpack_from("<II", image)
    b.check(
        sp == 0x20082000
        and reset & 1
        and 0x20000000 < reset < 0x20000000 + len(image) < 0x20080000,
        "RAM vector",
    )
    print("RAM", pin, flush=True)


def enter(image):
    with b.connect() as port:
        msg = b.info(port, image)
        b.check("hz=150000000 " in msg and "confirmed=1" in msg, "not idle")
        b.guard()
        b.to_rom(port)


def start():
    b.verify_app()
    return b.ram("trial")


def pilot():
    enter("fm33")
    start()
    with b.connect() as port:
        b.info(port, image)
        b.to_rom(port)
    a, t = start()
    b.wait_usb(a, b.ROM)
    print("unopened watchdog to ROM", round(time.monotonic() - t, 3), "s")
    b.resume()
    (out / "pilot.ok").write_text(pin)


def launch():
    b.check((out / "pilot.ok").read_text() == pin, "recovery not proven")
    enter("fm33")
    start()
    with b.connect() as port:
        measure.keep(port, image)
        b.check(b.request(port, "CASE X") == "R36 verified", "read-only XIP mismatch")


def finish():
    enter(image)
    b.resume()
    enter("fm33")
    b.resume()
    time.sleep(11)
    with b.connect() as port:
        msg = b.info(port, "fm33")
        b.check("hz=150000000 " in msg and "confirmed=1" in msg, "idle state")
    print("released 3-3, verified fm33, no flash writes, closed CDC", b.route(b.CDC))


def take(port, key):
    from evidence import validate

    b.check(
        re.fullmatch(r"[SNV][0-3]|[0145][0-3][0-4][0-9]", key) is not None, "command"
    )
    when = now()
    port.write(("CASE " + key + "\n").encode())
    line = b""
    until = time.monotonic() + 6
    while time.monotonic() < until:
        if b.STOP.exists() or b.STOP.is_symlink():
            port.write(b"STOP\n")
            raise InterruptedError("STOP")
        line += port.readline()
        if line.endswith(b"\n"):
            break
    msg = line.decode().strip()
    print(when, key, msg, flush=True)
    b.check(msg.startswith("R36 end="), "no data")
    row = dict(pair.split("=") for pair in msg.split()[1:])
    b.check(
        row["end"] in ("complete", "overrun")
        and 0 < int(row["trace"]) <= 26400
        and 0 < int(row["pcm"]) <= 172800,
        "bad record",
    )
    times = measure.binary(port, "TIMING", int(row["trace"]))
    pcm = measure.binary(port, "CAPTURE", int(row["pcm"]))
    row.update(image=image, time=when, key=key, sha256=hashlib.sha256(pcm).hexdigest())
    print(validate(row, times, pcm), flush=True)
    folder = out / "takes"
    folder.mkdir(exist_ok=True)
    (folder / (when + ".bin")).write_bytes(times)
    (folder / (when + ".json")).write_text(json.dumps(row))


def runs(keys):
    with b.connect() as port:
        b.check("confirmed=1" in b.info(port, image), "unconfirmed")
        for key in keys:
            require()
            take(port, key)


if __name__ == "__main__":
    os.umask(0o077)
    local()
    if len(sys.argv) > 1:
        require()
        with b.lock():
            print(now(), flush=True)
            if sys.argv[1] == "run" and len(sys.argv) > 2:
                runs(sys.argv[2:])
            else:
                {"pilot": pilot, "launch": launch, "finish": finish}[sys.argv[1]]()
            print(now(), flush=True)
