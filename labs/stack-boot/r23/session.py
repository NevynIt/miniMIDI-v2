# Adapted from DSP-VM spread/session.py 3213e96081f2.
"""One supervised R23 experiment, with automatic return to silent flash.

Use only with Jill's separate physical assignment. Based on R19 bench.py
and Probe Hub. No device discovery or changes at import time.
"""

import contextlib
import datetime
import hashlib
import json
import os
from pathlib import Path
import signal
import struct
import subprocess
import sys
import tempfile
import time

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent / "audio-buffers/host"))
import rig as r
from bench import inventory

BUILD = ROOT / "build-r23"
STOP = Path("/tmp/minimidi-watch-20261219/STOP")
LIMIT = datetime.datetime(2026, 12, 20, 6, 40, tzinfo=datetime.timezone.utc).timestamp()
CLAIM = "914f7547763b"
LEDGER = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
REVIEWED = "cdfcf18209c8b3b047d1ca9381d1869c52210b9f5b71475a964d10503c754f1e"
check = r.check


def live():
    check(time.time() < LIMIT and not os.path.lexists(STOP), "R23 stopped or expired")


def guard():
    live()
    active = subprocess.check_output(["python3", LEDGER, "status"], text=True).splitlines()
    check(
        [s for s in active if s.startswith("Active ")] == [f"Active R23 by stack-boot ({CLAIM})"],
        "Claim changed",
    )
    for p in Path("/proc").glob("[0-9]*/cmdline"):
        try:
            args = p.read_bytes().split(b"\0")
        except OSError:
            continue
        check(
            b"--operator" not in args
            and args[0].split(b"/")[-1] not in (b"openocd", b"picotool", b"arecord", b"aplay"),
            "Operator or device tool is running",
        )
    # BENCH.md permits the static guide on 8113. Positively identify it.
    listeners = {
        f"socket:[{row.split()[9]}]"
        for path in ("/proc/net/tcp", "/proc/net/tcp6")
        for row in Path(path).read_text().splitlines()[1:]
        if row.split()[1].endswith(":1FB1") and row.split()[3] == "0A"
    }
    for p in Path("/proc").glob("[0-9]*/fd/*"):
        try:
            target = os.readlink(p)
        except OSError:
            continue
        if target in listeners:
            proc = p.parents[1]
            args = (proc / "cmdline").read_bytes().split(bytes(1))
            script = proc / "cwd/tools/serve.py"
            check(
                args == [b"python3", b"tools/serve.py", b""]
                and script.read_bytes() == (r.HUB / "tools/serve.py").read_bytes(),
                "Unrecognized listener on the operator port",
            )
            listeners.remove(target)
        check(
            not target.startswith(
                ("/dev/lab-serial/", "/dev/ttyACM", "/dev/bus/usb/", "/dev/snd/", "/dev/hidraw")
            ),
            "USB or audio client active",
        )
    check(not listeners, "Operator status unknown")
    check(
        json.loads(r.REGISTRY.read_text()) == {str(i): b[2] for i, b in r.BOARDS.items()},
        "Registry mismatch",
    )
    check(len(r.payload(r.SILENT)) == 49152, "Unexpected baseline length")
    print(time.strftime("%FT%TZ", time.gmtime()), "Exclusive, operator stopped, registry matches")


def inspect(d, fd):
    # Reuse R02's UART role / UID, full flash, heartbeat and pin verification only.
    with r.Control(d,2) as c:
        r.pins(c)
        for q in ["STATUS","INFO","VERSION","PINS 1","PINS 2","PINS 3"]:
            print(c.ask(q))
    for i in r.BOARDS:
        r.verify(d, fd, i, r.SILENT)
    with r.Control(d, 2) as c:
        r.pins(c)
        with r.bridge(d, c, 3) as port:
            devices = {}
            inventory(port, devices, "devices")
            print(devices)
            check(
                devices["devices"] == dict(hubs=2, audio=1, studio=1, apc=1), "Unexpected inventory"
            )
        r.pins(c)
        for query in ("STATUS", "DIAG", "DIAG 1", "DIAG 2", "DIAG 3"):
            print(c.ask(query))
        diag = r.fields(c.ask("DIAG"))
        check(diag["oe"] == diag["pulls"] == "00000000", "Driven probe line")


def binary():
    blob = (BUILD / "pico/recovery.bin").read_bytes()
    check(hashlib.sha256(blob).hexdigest() == REVIEWED, "Image must be reviewed before use")
    nm = subprocess.check_output(["arm-none-eabi-nm", "-S", BUILD / "pico/recovery.elf"], text=True)
    symbols = {
        s[3]: (int(s[0], 16), int(s[1], 16))
        for s in map(str.split, nm.splitlines())
        if len(s) == 4 and s[2] == "B"
    }
    uid, n = symbols["r23_uid"]
    addr, size = symbols["capture"]
    check(
        n == 17
        and size == 134400
        and 0x20000000 + len(blob) <= uid < uid + n <= addr
        and addr + size <= 0x20040000,
        "SRAM bounds",
    )
    print("SRAM", REVIEWED, len(blob), hex(uid), hex(addr), size)
    return blob, uid, addr, size


def launch(d, fd, i, blob, uid):
    guard()
    expected = r.BOARDS[i][2]
    with tempfile.TemporaryDirectory() as name, r.target.Route(d, fd, 15, i).owned() as route:
        # Empty job reads the silicon's flash UID and halts. No payload, no writes to flash.
        check(r.target.job(route) == expected, "SWD UID mismatch")
        tmp = Path(name)
        (tmp / "ram").write_bytes(blob)
        (tmp / "uid").write_bytes(expected.encode() + b"\0")
        route.call(
            f"load_image {tmp}/ram 0x20000000 bin; dump_image {tmp}/read 0x20000000 {len(blob)}"
        )
        check((tmp / "read").read_bytes() == blob, "SRAM comparison failed")
        # Workbench and the SRAM image both install an SDK stack guard.
        # The SDK breaks on entry with the old guard still enabled. Return
        # core 0's MPU to reset state at the handoff, then verify the new one.
        route.call(f"dump_image {tmp}/before 0xe000ed94 4")
        before = int.from_bytes((tmp / "before").read_bytes(), "little")
        print("Previous MPU control", before)
        check(before in (0, 5), "Unexpected MPU configuration")
        live()
        route.call(
            f"load_image {tmp}/uid {uid:#x} bin; mww 0xe000e010 0; mww 0xe000e180 0xffffffff; "
            "mww 0xe000e280 0xffffffff; mww 0xe000ed94 0; reg control 0; reg xpsr 0x01000000; reg primask 0; resume 0x20000000"
        )
        time.sleep(0.15)
        route.call(f"dump_image {tmp}/after 0xe000ed94 4; dump_image {tmp}/io 0x40014090 24")
        check(int.from_bytes((tmp / "after").read_bytes(), "little") == 5, "New guard not enabled")
        check(
            not any(p & 0x2000 for p in struct.unpack("<6I", (tmp / "io").read_bytes())[::2]),
            "Unexpected pin output",
        )
        print("UID, SRAM, new MPU guard and idle GP18-20 verified", i, expected)


def take(d, fd, cmd, addr, size, folder):
    guard()
    with r.Control(d, 2) as c, contextlib.ExitStack() as stack:
        r.pins(c)
        ports = {}
        for i, b in r.BOARDS.items():
            p = ports[i] = stack.enter_context(r.bridge(d, c, i))
            r.identity(d, i, p)
            check(r.ask(p, "info", 1) == f"R23 idle {b[0]} {b[2]} hz=120000000", "Wrong test image")
        reports = []
        try:
            for i in (2, 3, 1):
                live()
                check(r.ask(ports[i], cmd, 0.4) == "ARM", "Arm failed")
            end = time.monotonic() + 5.4
            while time.monotonic() < end:
                live()
                time.sleep(0.025)
            for i, p in ports.items():
                live()
                line = r.ask(p, "stats", 0.6)
                check(line.startswith("R23 " + r.BOARDS[i][0] + " "), "Wrong report")
                print(line)
                reports.append(dict(field.split("=") for field in line.split()[2:]))
        finally:
            for p in ports.values():
                p.write(b"!")
            for p in ports.values():
                check(p.read_until(size=80) == b"IDLE\n", "Abort check failed")
    live()
    (folder / (cmd + ".json")).write_text(json.dumps(reports, indent=2))
    check(
        all(z["end"] == "1" and z["localOE"]=="0" for i, z in enumerate(reports)),
        "Incomplete take",
    )
    # Read a bounded SRAM window from A only after the PIO machines stop.
    with r.target.Route(d, fd, 20, 1).owned() as route:
        dest = folder / cmd
        route.call(f"dump_image {dest} {addr:#x} {size}")
        check(dest.stat().st_size == size, "Short PCM read")
    live()
    expected = folder / (cmd + ".ref")
    subprocess.run([BUILD / "recovery", cmd[0], cmd[1:], expected], check=True)
    fmt = "<67200h"
    actual = dest.read_bytes()
    diff = [
        a - b
        for a, b in zip(struct.unpack(fmt, actual), struct.unpack(fmt, expected.read_bytes()))
        if a != b
    ]
    print(
        cmd,
        "SHA256",
        hashlib.sha256(actual).hexdigest(),
        "different frames",
        len(diff),
        "max error",
        max(map(abs, diff), default=0),
    )
    check(
        not diff and all(z["late"] == "0" for z in reports),
        "Miss or difference, review before continuing",
    )


def main():
    check(
        len(sys.argv) >= 3 and sys.argv[1:3] == ["--assigned", CLAIM],
        "Only the current R23 assignment",
    )
    commands = sys.argv[3:]
    check(commands in ([],["201"]), "One reviewed take only")
    guard()
    blob, uid, addr, size = binary()
    d = r.choose(r.discover(), r.PROBE)
    with r.lock(r.PROBE) as fd:
        inspect(d, fd)
        if not commands:
            return
        folder = Path(tempfile.mkdtemp(prefix="r23-", dir="/dev/shm"))
        print("Private digital comparison", folder)
        touched = []
        try:
            for i in (3, 2, 1):
                live()
                touched.append(i)
                launch(d, fd, i, blob, uid)
            time.sleep(0.4)
            for cmd in commands:
                take(d, fd, cmd, addr, size, folder)
        finally:
            signal.signal(signal.SIGTERM, signal.SIG_IGN)
            signal.signal(signal.SIGINT, signal.SIG_IGN)
            # Just reset each temporary SRAM image into its verified original flash.
            # No repeat of trial commands on a failure.
            failures = []
            for i in reversed(touched):
                try:
                    with r.target.Route(d, fd, 15, i).owned() as route:
                        route.call("halt; " + r.target.WATCHDOG)
                except Exception as e:
                    failures.append(str(e))
            time.sleep(4)
            inspect(d, fd)
            check(not failures, str(failures))
    print("Released", time.strftime("%FT%TZ", time.gmtime()))


if __name__ == "__main__":

    def interrupt(*args):
        raise InterruptedError("R23 interrupted")

    signal.signal(signal.SIGTERM, interrupt)
    main()
