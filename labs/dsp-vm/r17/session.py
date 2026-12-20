"""R17 attended logbook. No hardware commands by default. Never writes flash."""

import datetime
import hashlib
import os
import struct
import subprocess
import sys
import time
from pathlib import Path

lab = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(lab / "r33"))
import board as b
import measure

out = lab / "build-r17"
trial_digest = "37ce3b8fd7d21cf01303b3527041a1100d883adf4ef2b8fd9b0c9c6d81ca7cb5"
helper = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"


def now():
    return datetime.datetime.now(datetime.UTC).isoformat()


def require():
    b.guard()
    b.check(
        not b.STOP.is_symlink()
        and __debug__
        and os.environ.get("R17_SLOT") == "4a914819d2a9",
        "unassigned",
    )
    lines = subprocess.check_output(
        ["python3", helper, "status"], text=True
    ).splitlines()
    b.check("Active R17 by dsp-vm (4a914819d2a9)" in lines, "R17 closed")
    b.check("0000:c8:00.0" in b.USB.resolve().parts, "controller changed")


def local():
    b.BUILD = out
    b.RAM_SHA = {"trial": trial_digest}
    uf = b.verify_ram("trial").read_bytes()
    image = b"".join(uf[i + 32 : i + 288] for i in range(0, len(uf), 512))
    sp, reset = struct.unpack_from("<II", image)
    b.check(
        sp == 0x20082000
        and reset & 1
        and 0x20000000 < reset < 0x20000000 + len(image) < 0x2007D000,
        "RAM bounds",
    )
    sd = (out / "simulated.sd").read_bytes()
    b.check(
        len(sd) == 6 * 2048
        and all(
            sd[i + 64 : i + 64 + 128] not in image for i in range(0, 5 * 2048, 2048)
        ),
        "embedded guest",
    )
    print("RAM", trial_digest, "mock card", hashlib.sha256(sd).hexdigest(), flush=True)


def enter(name):
    with b.connect() as port:
        msg = b.info(port, name)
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
        b.info(port, "r17")
        b.to_rom(port)
    a, t = start()
    b.wait_usb(a, b.ROM)
    print("unopened watchdog to ROM", round(time.monotonic() - t, 3), "s")
    b.resume()


def finish():
    enter("r17")
    b.resume()
    enter("fm33")
    b.resume()
    time.sleep(11)
    with b.connect() as port:
        msg = b.info(port, "fm33")
        b.check("hz=150000000 " in msg and "confirmed=1" in msg, "idle state")
    print("released 3-3, verified fm33, no flash writes, closed CDC", b.route(b.CDC))


def mount(port):
    sd = (out / "simulated.sd").read_bytes()
    b.check(b.request(port, "CASE 0") == "R17 no card", "unexpected guest at boot")

    def page(data, success):
        for i in range(0, len(data), 16):
            b.guard()
            port.write(("CASE +" + data[i : i + 16].hex() + "\n").encode())
            msg = port.readline().strip()
            b.check(msg == (success if i == 2032 else b"+"), f"page {i}: {msg!r}")

    # Deliberately corrupt one disposable page. Retransmit from sector zero.
    page(bytes(2048), b"R17 denied")
    for pos in range(0, len(sd), 2048):
        page(sd[pos : pos + 2048], b"R17 page")
    print("Bad page rejected, six pins matched.")
    b.check(b.request(port, "CASE +" + "00" * 16) == "R17 locked", "media not sealed")


def launch():
    enter("fm33")
    start()
    with b.connect() as port:
        measure.keep(port, "r17")
        mount(port)


def stall():
    addr = b.route(b.CDC)
    with b.connect() as port:
        b.info(port, "r17")
        b.guard()
        t = time.monotonic()
        b.check(
            b.request(port, "CASE HANG") == "R17 entered watchdog trial",
            "unexpected reply",
        )
    b.wait_usb(addr, b.ROM)
    print("non-returning guest to verified ROM", round(time.monotonic() - t, 3), "s")
    b.resume()


def take(port, mode, voices):
    import json

    b.check(0 <= mode <= 8 and voices in range(18, 49, 3), "range")
    b.guard()
    b.check(b.request(port, f"CASE {mode}") == "R17 ready", "selection")
    when = now()
    port.write(f"RUN 150 {voices}\n".encode())
    line = b""
    until = time.monotonic() + 5
    while time.monotonic() < until:
        if b.STOP.exists() or b.STOP.is_symlink():
            port.write(b"STOP\n")
            raise InterruptedError("STOP")
        line += port.readline()
        if line.endswith(b"\n"):
            break
    text = line.decode().strip()
    print(when, text, flush=True)
    b.check(text.startswith("R17 end="), "no data")
    row = dict(pair.split("=") for pair in text.split()[1:])
    count = int(row["slots"])
    b.check(
        row["end"] in ("complete", "overrun")
        and int(row["mode"]) == mode
        and int(row["width"]) * 3 == voices
        and 600 < count <= 3300,
        "bad record",
    )
    times = measure.binary(port, "TIMING", count * 10)
    pcm = measure.binary(port, "CAPTURE", (count - 600) * 64)
    expected = subprocess.check_output([out / "host", str(voices), str(mode)])
    if mode not in (4, 5):
        b.check(
            expected
            == subprocess.check_output([lab / "build-r16/reference", str(voices)]),
            "R16 changed",
        )
    b.check(pcm == expected[600 * 64 : count * 64], "capture mismatch")
    digest = 2166136261
    for (x,) in struct.iter_unpack("<H", expected[: count * 64]):
        digest = ((digest ^ x) * 16777619) & 0xFFFFFFFF
    b.check(row["hash"] == f"{digest:08x}", "full hash mismatch")
    work = sorted(t[0] for t in struct.iter_unpack("<5H", times))
    b.check(max(work) == int(row["work"]) and sum(work) == int(row["total"]), "timing")
    row.update(
        time=when,
        p99=work[(99 * count - 1) // 100],
        sha256=hashlib.sha256(pcm).hexdigest(),
        differences=0,
        samples=len(pcm) // 2,
    )
    folder = out / "takes"
    folder.mkdir(exist_ok=True)
    (folder / (when + ".bin")).write_bytes(times)
    (folder / (when + ".json")).write_text(json.dumps(row))


def runs(values):
    with b.connect() as port:
        b.check("confirmed=1" in b.info(port, "r17"), "unconfirmed")
        for value in values:
            require()
            take(port, *map(int, value.split("/")))


if __name__ == "__main__":
    os.umask(0o077)
    local()
    if len(sys.argv) > 1:
        require()
        with b.lock():
            print(now())
            if sys.argv[1] == "run" and len(sys.argv) > 2:
                runs(sys.argv[2:])
            else:
                {"pilot": pilot, "launch": launch, "stall": stall, "finish": finish}[
                    sys.argv[1]
                ]()
            print(now())
