"""One assigned, silent SRAM trial, restricted to Probe Hub at 3-1."""

import contextlib
import hashlib
import json
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

LAB = Path(__file__).resolve().parents[1]
OUT = LAB / "build/r37"
LEDGER = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
CLAIM = "322ee51ff50b"
sys.path.insert(0, str(LAB.parent / "usb-descriptors/r29"))
# R29's path-restricted discovery, lock, UID, pin and guard checks. Import
# changes cwd to the primary Probe Hub directory, never starts a session.
import guard as g
from guard import check


def live():
    g.gate()
    current = subprocess.check_output(
        ["python3", LEDGER, "status"], text=True
    ).splitlines()
    check(f"Active R37 by audio-buffers ({CLAIM})" in current, "R37 inactive")


@contextlib.contextmanager
def session():
    live()
    with g.lock(g.PROBE) as fd:
        device = g.choose(g.link.discover(), g.PROBE)
        print(g.utc(), device)
        g.exclusive(device)
        with g.Control(device, 2) as c:
            g.idle(c)
            for msg in ("STATUS", "INFO", "VERSION", "PINS 1", "PINS 2", "PINS 3"):
                print(c.ask(msg))
        try:
            g.inspect(device, fd)
            yield device, fd
        finally:
            with g.Control(device, 2) as c:
                g.idle(c)
    print(g.utc(), "probe released")


def image():
    elf = OUT / "pico/lane.elf"
    blob = elf.with_suffix(".bin").read_bytes()
    digest = hashlib.sha256(blob).hexdigest()
    check(
        digest == "aa63e40827e7e9c342e0869d1b92ad477afa77371525fe02500d8b386d5a7cdb",
        "Image changed",
    )
    nm = subprocess.check_output(["arm-none-eabi-nm", "-S", elf], text=True)
    symbols = {
        s[-1]: int(s[0], 16) for s in map(str.split, nm.splitlines()) if len(s) >= 3
    }
    uid = symbols["r37_uid"]
    cap = symbols["capture"]
    w = symbols["witness"]
    check(
        0x20000000 + len(blob)
        <= uid
        < uid + 17
        <= symbols["__bss_start__"]
        <= cap
        < cap + 150000
        <= w
        < w + 8192
        <= symbols["__bss_end__"]
        <= symbols["__StackBottom"]
        == 0x20040000
        and symbols["__StackTop"] == 0x20042000,
        "SRAM range",
    )
    print("R37 verified SRAM layout", digest, len(blob))
    return blob, uid, cap, w


def ask(port, line):
    g.gate()
    port.write(line.encode() + b"\n")
    raw = port.read_until(size=550)
    check(raw.endswith(b"\n"), "Short UART response")
    return raw.decode().strip()


def take(d, fd, folder, cap, w):
    live()
    reports = {}
    with g.Control(d, 2) as c, contextlib.ExitStack() as stack:
        g.idle(c)
        ports = {}
        for i, b in g.BOARDS.items():
            g.identity(d, c, i)
            port = ports[i] = stack.enter_context(g.bridge(d, c, i))
            check(
                ask(port, "info") == f"R37 idle {b[0]} {b[2]} hz=120000000",
                "Wrong image",
            )
        try:
            for i in (2, 3, 1):
                check(ask(ports[i], "R37-Go") == "ARM", "Arming failed")
            print(g.utc(), "Clock started, 7500 slots")
            end = time.monotonic() + 5.18
            while time.monotonic() < end:
                g.gate()
                time.sleep(0.025)
            for i, p in ports.items():
                answer = ask(p, "stats")
                print(g.utc(), answer)
                role = g.BOARDS[i][0]
                check(answer.startswith(f"R37 {role} "), "Wrong report")
                reports[role] = {
                    k: int(v)
                    for k, v in (field.split("=") for field in answer.split()[2:])
                }
        finally:
            # Release the clock first, even on a stop.
            for p in ports.values():
                p.write(b"!")
            for p in ports.values():
                check(p.read_until(size=80) == b"IDLE\n", "Abort check failed")
    (folder / "stats.json").write_text(json.dumps(reports, indent=2) + "\n")
    check(
        all(r["localOE"] == 0 and r["end"] == 1 for r in reports.values()), "Check take"
    )
    # No live SWD traffic during the trial. Read frozen evidence after PIO stops.
    for i, b in g.BOARDS.items():
        g.gate()
        with g.target.Route(d, fd, 20, i).owned() as route:
            for suffix, start, n in [("bin", cap, 150000), ("frames", w, 8192)]:
                g.gate()
                path = folder / (b[0] + "." + suffix)
                route.call(f"dump_image {path} {start:#x} {n}")
                check(path.stat().st_size == n, "Short read")
                print(g.utc(), path.name, hashlib.sha256(path.read_bytes()).hexdigest())


def run(d, fd):
    blob, uid, cap, w = image()
    folder = Path(tempfile.mkdtemp(prefix="take-", dir=OUT))
    print("Private trial", folder)
    touched = []
    try:
        for i in (3, 2, 1):
            live()
            touched.append(i)
            g.launch(d, fd, i, blob, uid)
        take(d, fd, folder, cap, w)
    finally:
        signal.signal(signal.SIGTERM, signal.SIG_IGN)
        signal.signal(signal.SIGINT, signal.SIG_IGN)
        g.cleaning = True
        failures = []
        for i in reversed(touched):
            try:
                with g.target.Route(d, fd, 15, i).owned() as route:
                    route.call("halt; " + g.target.WATCHDOG)
            except Exception as e:
                failures.append(str(e))
        time.sleep(4.5)
        print(g.utc(), "Verify silent handback")
        g.inspect(d, fd)
        check(not failures, str(failures))


if __name__ == "__main__":

    def stop(*args):
        raise InterruptedError("Cancelled")

    signal.signal(signal.SIGTERM, stop)
    check(sys.argv[1:] in ([CLAIM, "inspect"], [CLAIM, "take"]), "R37 only")
    with session() as (device, fd):
        if sys.argv[2] == "take":
            run(device, fd)
