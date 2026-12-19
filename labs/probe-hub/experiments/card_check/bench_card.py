"""Local-only access to the assigned A. Use from the Probe Hub lab directory."""

import hashlib
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time
import zlib

from bench import PROBE, bridge
from link import Control, check, choose, discover, fields, lock
from run import identity
from r01.rig import SILENT, REGISTRY, ROUNDS, payload, pins, registry
import target

PRIVATE = Path(".private/card-check")
TEST = Path("build/card-check/pico/card_check.uf2")
SAVED = PRIVATE / "slot1.bin"


def guard():
    queue = subprocess.check_output(["python3", ROUNDS, "status"], text=True)
    if "Idle" not in queue.splitlines():
        # A queued offline task can coexist with a direct hardware assignment.
        # Pin that operator's explicit release. Any new ledger event stops us.
        latest = subprocess.check_output(["python3", ROUNDS, "history"]).splitlines()[-1]
        check(
            b"No hardware possession." in latest
            and hashlib.sha256(latest).hexdigest() == os.getenv("CARD_OFFLINE_NOTE"),
            "Recheck exclusive bench access",
        )
    registry()
    for path in ("/proc/net/tcp", "/proc/net/tcp6"):
        check(
            not any(
                row.split()[1].endswith(":1FB1") and row.split()[3] == "0A"
                for row in Path(path).read_text().splitlines()[1:]
            ),
            "Stop operator first",
        )


def image():
    a = target.target_image(TEST)
    check(
        a == target.target_image(TEST.with_suffix(".elf"))
        and b"CHECK " + version() + b" A" in a,
        "Build mismatch",
    )
    return a


def version():
    return TEST.with_name("source.txt").read_bytes().strip()


def who(port):
    port.write(b"who\n")
    check(
        port.read_until(size=80) == b"CHECK " + version() + b" A\n",
        "Wrong card fixture",
    )


def verify(d, fd, live, save=False):
    silent = payload(SILENT)
    trial = image()
    with Control(d, 2) as c:
        pins(c)
        with bridge(d, c, 1) as p:
            identity(d, 1, p)
            if live:
                who(p)
    with tempfile.TemporaryDirectory() as tmp, target.Route(d, fd, 20, 1).owned() as r:
        base = Path(tmp)
        cmd = f"dump_image {base}/app 0x10000000 {max(len(silent),len(trial))}; dump_image {base}/gpio 0x40014090 24"
        if not live:
            cmd += f"; dump_image {base}/one 0x20040000 88; sleep 40; dump_image {base}/two 0x20040000 88"
        r.call(cmd)
        blob = (base / "app").read_bytes()
        expected = trial if live else silent
        check(blob.startswith(expected), "Unexpected running firmware")
        gpio = struct.unpack("<6I", (base / "gpio").read_bytes())
        check(all((p & 0x2000) == 0 for p in gpio[::2]), "Audio pins driving")
        if not live:
            beats = []
            for name in ("one", "two"):
                magic, _, beat, _, _, _, errors, _, uid, tag = struct.unpack(
                    "<8I8s48s", (base / name).read_bytes()
                )
                check(
                    magic == 0x48554231
                    and uid.hex().upper() == "5044187888936B1C"
                    and tag.split(b"\0")[0] == b"web-A-01604f693d9d"
                    and not errors,
                    "Silent witness",
                )
                beats.append(beat)
            check(beats[0] != beats[1], "No heartbeat")
            print("A silent heartbeat", beats)
            if save:
                with SAVED.open("xb") as f:
                    f.write(blob)
                SAVED.with_suffix(".sha256").write_text(
                    hashlib.sha256(blob).hexdigest()
                )
            check(blob == SAVED.read_bytes(), "Full span differs")
        print("Readback OK", len(blob), "audio outputs disabled")


def command(d, c, cmd):
    check(
        len(cmd.encode()) < 1024 and all(ord(x) >= 32 and ord(x) != 127 for x in cmd),
        "Invalid request",
    )
    data = bytearray()
    footer = None
    with bridge(d, c, 1) as p:
        identity(d, 1, p)
        who(p)
        p.timeout = 90 if cmd.startswith("create ") else 10
        p.write((cmd + "\n").encode())
        for _ in range(8200):
            line = p.read_until(size=1500)
            check(line.endswith(b"\n"), "Incomplete reply")
            if line.startswith(b"DATA "):
                check(footer is None and cmd.startswith("read "), "Unexpected data")
                data += bytes.fromhex(line[5:].decode("ascii"))
                continue
            line = line.decode("utf8").strip("\n")
            print(line, flush=True)
            check(not line.startswith("ERR"), "Card check failed")
            if line.startswith("FILE "):
                check(footer is None and cmd.startswith("read "), "Unexpected footer")
                footer = line
            if line == "OK":
                break
        else:
            raise ValueError("Too many replies")
    if cmd.startswith("read "):
        # Drain the final OK before validating. Unlike probe replies, FILE
        # has a single prefix token, so the first field is already the size.
        check(footer is not None, "Missing file footer")
        f = dict(word.split("=", 1) for word in footer.split()[1:])
        check(
            len(data) == int(f["read"]) == min(int(cmd.split()[1]), int(f["size"]))
            and zlib.crc32(data) == int(f["crc"], 16),
            "Transfer integrity",
        )
        (PRIVATE / "reply").write_bytes(data)


def main(action, *args):
    os.umask(0o077)
    PRIVATE.mkdir(parents=True, mode=0o700, exist_ok=True)
    check(
        not PRIVATE.is_symlink() and (PRIVATE.stat().st_mode & 0o077) == 0,
        "Expected private directory",
    )
    guard()
    for f in Path("/proc").glob("[0-9]*/fd/*"):
        try:
            name = os.readlink(f)
        except OSError:
            continue
        check(
            not name.startswith(
                ("/dev/lab-serial/", "/dev/ttyACM", "/dev/bus/usb/", "/dev/hidraw")
            ),
            "Competing handle",
        )
    registry_before = REGISTRY.read_bytes()
    d = choose(discover(), PROBE)
    with lock(PROBE) as fd:
        with Control(d, 2) as c:
            pins(c)
            before = fields(c.ask("DIAG 1"))
        if action in ("install", "restore"):
            restore = action == "restore"
            verify(d, fd, restore, save=not restore)
            path = TEST
            if restore:
                check(
                    SAVED.read_bytes().startswith(payload(SILENT))
                    and hashlib.sha256(SAVED.read_bytes()).hexdigest()
                    == SAVED.with_suffix(".sha256").read_text(),
                    "Bad backup",
                )
                path = SAVED
            guard()
            with target.Route(d, fd, 45, 1).owned() as r:
                print(r.flash(path))
            time.sleep(0.5)
            verify(d, fd, not restore)
        elif action == "handback":
            verify(d, fd, False)
        else:
            check(
                action in ("status", "ls", "read", "create", "verify"),
                "Unknown operation",
            )
            with Control(d, 2) as c:
                pins(c)
                command(d, c, " ".join((action, *args)))
        with Control(d, 2) as c:
            pins(c)
            after = fields(c.ask("DIAG 1"))
            check(
                all(before[k] == after[k] for k in ("overflow", "errors")),
                "UART errors",
            )
            print(c.ask("STATUS"))
            print(c.ask("DIAG 1"))
    check(REGISTRY.read_bytes() == registry_before, "Registry changed")


if __name__ == "__main__":
    main(*sys.argv[1:])
