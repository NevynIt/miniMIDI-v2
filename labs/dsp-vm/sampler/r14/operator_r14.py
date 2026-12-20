"""One attended R14 session on A. Reuses the R02/R22 silent baseline checks.
No discovery, probe, storage or audio actions at import. Requires the live claim.
"""

import datetime
import hashlib
import json
import os
import select
import signal
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT.parent / "audio-buffers/host"))
import rig as r

from palette import BUILD as PRIVATE
from palette import palette

sys.path.append(str(ROOT / "spread"))

from session import inspect

BUILD = ROOT / "build-r14"
STOP = Path("/tmp/minimidi-watch-20261219/STOP")
LIMIT = datetime.datetime(2026, 12, 20, 6, 40, tzinfo=datetime.UTC).timestamp()
CLAIM = "1b390557e734"
LEDGER = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
REVIEWED = "6048b6538f24ec12c9685e508b70347310ee03b33e853b6829a2daa6839d753f"
check = r.check


def live():
    check(time.time() < LIMIT and not os.path.lexists(STOP), "R14 stopped or expired")


def guard():
    live()
    active = subprocess.check_output(
        ["python3", LEDGER, "status"], text=True
    ).splitlines()
    check(
        [s for s in active if s.startswith("Active ")]
        == [f"Active R14 by dsp-vm ({CLAIM})"],
        "Claim changed",
    )
    for p in Path("/proc").glob("[0-9]*/cmdline"):
        try:
            args = p.read_bytes().split(b"\0")
        except OSError:
            continue
        check(
            b"--operator" not in args
            and args[0].split(b"/")[-1]
            not in (b"openocd", b"picotool", b"arecord", b"aplay"),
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
                (
                    "/dev/lab-serial/",
                    "/dev/ttyACM",
                    "/dev/bus/usb/",
                    "/dev/snd/",
                    "/dev/hidraw",
                )
            ),
            "USB or audio client active",
        )
    check(not listeners, "Operator status unknown")
    check(
        json.loads(r.REGISTRY.read_text())
        == {str(i): b[2] for i, b in r.BOARDS.items()},
        "Registry mismatch",
    )
    check(len(r.payload(r.SILENT)) == 49152, "Unexpected baseline length")
    print(
        time.strftime("%FT%TZ", time.gmtime()),
        "Exclusive, operator stopped, registry matches",
    )


def launch(d, fd, blob, uid):
    i = 1
    guard()
    expected = r.BOARDS[i][2]
    with (
        tempfile.TemporaryDirectory() as name,
        r.target.Route(d, fd, 15, i).owned() as route,
    ):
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
        route.call(
            f"dump_image {tmp}/after 0xe000ed94 4; dump_image {tmp}/io 0x40014090 24"
        )
        check(
            int.from_bytes((tmp / "after").read_bytes(), "little") == 5,
            "New guard not enabled",
        )
        check(
            not any(
                p & 0x2000 for p in struct.unpack("<6I", (tmp / "io").read_bytes())[::2]
            ),
            "Unexpected pin output",
        )
        print("UID, SRAM, new MPU guard and idle GP18-20 verified", i, expected)


def image():
    elf = BUILD / "pico/r12.elf"
    data = elf.with_suffix(".bin").read_bytes()
    check(hashlib.sha256(data).hexdigest() == REVIEWED, "Review image first")
    nm = subprocess.check_output(["arm-none-eabi-nm", "-S", elf], text=True)
    symbols = [s.split() for s in nm.splitlines() if s.endswith(" B uid")]
    check(len(symbols) == 1 and int(symbols[0][1], 16) == 17, "Bad UID symbol")
    uid = int(symbols[0][0], 16)
    check(
        0x20000000 + len(data) <= uid < 0x2003FFEF and r.BOARDS[1][2].encode() in data,
        "Not the approved SRAM fixture",
    )
    check(
        not any(
            s in nm
            for s in ("disk_write", " f_write", "f_mkfs", "tud_init", "tuh_init")
        ),
        "Unexpected storage or USB symbol",
    )
    print("SRAM", REVIEWED, len(data), hex(uid))
    return data, uid


def receive(port, timeout=3):
    until = time.monotonic() + timeout
    data = bytearray()
    while len(data) < 1024 and time.monotonic() < until:
        live()
        data.extend(port.read_until(size=1024 - len(data)))
        if data.endswith(b"\n"):
            check(not data.startswith(b"ERR"), "SRAM command refused")
            return data[:-1].decode()
    raise TimeoutError("Missing or incomplete reply")


def ask(port, msg, timeout=3):
    live()
    raw = msg.encode()
    check(len(raw) < 1000 and not any(k < 32 for k in raw), "Invalid request")
    port.write(raw + b"\n")
    return receive(port, timeout)


def inventory(port):
    known, expected = json.loads((PRIVATE / "inventory.json").read_text())
    reply = ask(port, "card")
    status, _, cid = reply.partition(" cid=")
    print(status)
    check(
        cid == known
        and status.startswith("mount=0 status=0 sectors=61952000 spi=12500000 fmt=3 "),
        "Media changed or unhealthy",
    )
    todo, found = ["miniMIDI"], {}
    while todo:
        folder = todo.pop()
        line = ask(port, "ls " + folder)
        while line != "end 0":
            check(line[:2] in ("D ", "F "), "Bad directory")
            kind, size, name = line.split(" ", 2)
            path = folder + "/" + name
            if (
                kind == "D"
                and (
                    folder != "miniMIDI"
                    or any(tag in name.lower() for tag in ("sampl", "sf2", "decent"))
                )
                and path.count("/") < 10
            ):
                todo.append(path)
            if kind == "F" and name.rsplit(".", 1)[-1].lower() in (
                "sf2",
                "dspreset",
                "wav",
                "aif",
                "aiff",
                "sf3",
            ):
                found[path] = int(size)
            check(len(found) <= 20000, "Unexpected inventory")
            line = receive(port)
    check(found == expected, "Library inventory changed")
    print("Matched private CID and R12 inventory", len(found), "files")


def verify(port):
    begin = time.monotonic()
    line = ask(port, "verify", 80)
    while line.startswith("scanned MiB="):
        print(time.strftime("%T", time.gmtime()), line)
        line = receive(port, 80)
    check(line.startswith("ready files=19 zones=127 "), "Verification failed")
    print(line, "wall_s=%.3f" % (time.monotonic() - begin))


def stats(port):
    row = ask(port, "stats")
    check("failures=0 " in row, "Card read failed")
    print(row)


def trials(port):
    port.timeout = 0.15
    check(
        ask(port, "who") == "R12 A " + r.BOARDS[1][2] + " 125000000",
        "Incorrect SRAM role",
    )
    inventory(port)
    check(
        ask(port, "speed") == "spi=20833333" and ask(port, "burst 1") == "ok",
        "Unexpected SPI",
    )
    packet = palette()
    check(ask(port, "begin") == "ready", "No loader")
    for pos in range(0, len(packet), 64):
        part = packet[pos : pos + 64]
        check(
            ask(port, "add " + part.hex()) == "ok " + str(pos + len(part)),
            "Upload refused",
        )
    print(
        "Verifying all originals before activation. SPI 20833333 Hz, burst DMA, CRC16"
    )
    verify(port)
    comparison = ask(port, "compare", 30)
    check(comparison == "matched ranges=381", "Incomplete range check")
    print(comparison)
    stats(port)
    pieces = [
        "kit",
        "organ",
        "layers",
        "stereo",
        "loose",
        "change",
        "octave",
        "overlap",
        "capped",
    ]
    while True:
        print(
            "One take (piece keys blocks [rolling=17 share=1 wet=1 reference=0 split=1]), finish or stop",
            flush=True,
        )
        end = time.monotonic() + 240
        while not select.select([sys.stdin], [], [], 0.2)[0]:
            live()
            check(time.monotonic() < end, "Inactive operator")
        line = sys.stdin.readline().strip()
        if line == "finish":
            stats(port)
            verify(port)
            stats(port)
            return
        if not line or line == "stop":
            return
        parts = line.split()
        if (
            len(parts) not in range(3, 9)
            or parts[0] not in pieces
            or not all(s.isdigit() for s in parts[1:])
        ):
            print("Unknown take")
            continue
        keys, blocks, rolling, share, wet, ref, split = (
            list(map(int, parts[1:])) + [17, 1, 1, 0, 1][len(parts) - 3 :]
        )
        if not (
            1 <= keys <= 8
            and 1 <= blocks <= 6000
            and 4 <= rolling <= 48
            and all(x in (0, 1) for x in (share, wet, ref, split))
        ):
            print("Invalid bounds")
            continue
        t = ask(port, f"arm {rolling} {share} {wet} {split}")
        check(t.startswith("armed "), "Preparation failure")
        v = ask(port, f"run {pieces.index(parts[0])} {keys} {blocks} {ref}", 45)
        check(v.startswith("render "), "Render failure")
        print(
            "take", parts[0], keys, blocks, rolling, share, wet, ref, t, v, flush=True
        )


def main():
    check(
        sys.argv[1:] in ([CLAIM, "check"], [CLAIM, "assigned"]),
        "Requires live R14 assignment",
    )
    guard()
    data, uid = image()
    subprocess.run([r.HUB / "host/probe", "list"], check=True)
    d = r.choose(r.discover(), r.PROBE)
    check(d.path == "3-1" and d.serial == r.PROBE, "Wrong probe")
    with r.lock(r.PROBE) as fd:
        with r.Control(d, 2) as c:
            r.pins(c)
            for q in (
                "STATUS",
                "INFO",
                "VERSION",
                "SELFTEST",
                "PINS 1",
                "PINS 2",
                "PINS 3",
                "DIAG",
            ):
                print(c.ask(q))
            diag = r.fields(c.ask("DIAG"))
            check(
                diag["oe"] == diag["pulls"] == "00000000" and diag["faults"] == "0",
                "Probe busy",
            )
        inspect(d, fd)
        if sys.argv[-1] == "check":
            return
        check(sys.stdin.isatty(), "Attended only")
        guard()
        try:
            launch(d, fd, data, uid)
            with r.Control(d, 2) as c:
                r.pins(c)
                with r.bridge(d, c, 1) as uart:
                    trials(uart)
        finally:
            signal.signal(signal.SIGTERM, signal.SIG_IGN)
            signal.signal(signal.SIGINT, signal.SIG_IGN)
            with r.target.Route(d, fd, 15, 1).owned() as route:
                route.call("halt; " + r.target.WATCHDOG)
            time.sleep(1)
            inspect(d, fd)
    print("Released", time.strftime("%FT%TZ", time.gmtime()))


if __name__ == "__main__":

    def interrupt(*args):
        raise InterruptedError("R14 interrupted")

    signal.signal(signal.SIGTERM, interrupt)
    main()
