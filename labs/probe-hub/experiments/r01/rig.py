"""Local-only acoustic checks and SWD installation. Run from labs/probe-hub."""

import datetime
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time
from zoneinfo import ZoneInfo

from bench import PROBE, WORKBENCH, BOARDS, bridge
from link import Control, choose, discover, fields, lock, check
from run import status, slow, identity, ask
import target

STOP = "/tmp/minimidi-r30-80f4c69a61bb.stop"
PRIOR_STOP = "/tmp/minimidi-r01-74bcbada63f7.stop"
ROUNDS = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
END = datetime.datetime(2026, 12, 20, tzinfo=ZoneInfo("Europe/Rome")).timestamp()
SILENT = Path("artifacts/probe-hub-workbench.uf2")
TRIAL = Path("build/r30/pico/r01.uf2")
REGISTRY = target.STATE / (PROBE + ".slots.json")
target.ocd_args = slow


def closed():
    return (
        os.path.lexists(STOP)
        or os.path.lexists(PRIOR_STOP)
        or not END - 86400 <= time.time() < END - 15
    )


def guard(restore=False):
    # A closed window permits only mute, restoring silence and verifying it.
    check(not closed() or restore, "STOP. Restore silence only.")
    check(
        "Active R30 by probe-hub (80f4c69a61bb)"
        in subprocess.check_output(
            ["python3", ROUNDS, "status"], text=True
        ).splitlines(),
        "Not the current R30 operator",
    )
    check(not closed() or restore, "STOP. Restore silence only.")


def registry():
    check(
        json.loads(REGISTRY.read_text()) == {str(i): b[2] for i, b in BOARDS.items()},
        "Registry mismatch",
    )


def devices(restore=False):
    guard(restore)
    registry()
    for path in ("/proc/net/tcp", "/proc/net/tcp6"):
        check(
            not any(
                r.split()[1].endswith(":1FB1") and r.split()[3] == "0A"
                for r in Path(path).read_text().splitlines()[1:]
            ),
            "Operator service still up",
        )
    for f in Path("/proc").glob("[0-9]*/fd/*"):
        try:
            name = os.readlink(f)
        except OSError:
            continue
        check(
            not name.startswith(
                ("/dev/lab-serial/", "/dev/ttyACM", "/dev/bus/usb/", "/dev/hidraw")
            ),
            "USB client present",
        )
    return choose(discover(), PROBE)


def pins(c):
    status(c)
    check(fields(c.ask("INFO"))["profile"] == "bench", "Wrong profile")
    for i, b in BOARDS.items():
        p = fields(c.ask(f"PINS {i}"))
        check(
            tuple(int(p[k]) for k in ("swclk", "swdio", "tx", "rx")) == b[3]
            and p["run_enabled"] == "0",
            "Wrong pins",
        )


def payload(path):
    data = target.target_image(path)
    check(data == target.target_image(path.with_suffix(".elf")), "ELF mismatch")
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if path == SILENT:
        check(
            WORKBENCH == "01604f693d9d"
            and digest
            == "a24b2616d51f8cf846436988ab9f45d086dbec57036b73c0a6ae242bef622c30"
            == Path(str(path) + ".sha256").read_text().strip(),
            "Wrong recovery image",
        )
    else:
        check(
            path == TRIAL and b"R30 idle " in data and version().encode() in data,
            "Wrong test fixture",
        )
    print(path, digest)
    return data


def version():
    return TRIAL.with_name("source.txt").read_text().strip()


def fixture(port, i):
    check(
        ask(port, "who", 1)
        == f"R30 idle {version()} {BOARDS[i][0]} {BOARDS[i][2]} 120000000",
        "Unexpected R30 state",
    )


def verify(d, fd, i, path, restore=False):
    guard(restore)
    image = payload(path)
    with Control(d, 2) as c:
        pins(c)
        with bridge(d, c, i) as port:
            identity(d, i, port)
            if path == TRIAL:
                fixture(port, i)
    guard(restore)
    with tempfile.TemporaryDirectory() as tmp, target.Route(d, fd, 10, i).owned() as r:
        # Never inspect mic SRAM. Read only the workbench heartbeat and installed flash.
        cmd = f"dump_image {tmp}/app 0x10000000 {len(image)}"
        if path == SILENT:
            cmd += f"; dump_image {tmp}/one 0x20040000 88; sleep 40; dump_image {tmp}/two 0x20040000 88"
        cmd += (
            f"; dump_image {tmp}/gpio 0x40014090 24; dump_image {tmp}/pio 0x50200000 4"
        )
        r.call(cmd)
        values = struct.unpack("<6I", Path(tmp, "gpio").read_bytes())
        sm = int.from_bytes(Path(tmp, "pio").read_bytes(), "little") & 15
        print(
            i,
            "PIO0 SM enable mask",
            sm,
            "GP18-20 status/ctrl",
            *[hex(v) for v in values],
        )
        for pin, (pad, ctrl) in enumerate(zip(values[::2], values[1::2]), 18):
            if path == SILENT or (pin == 20 and i == 2):
                check(not pad & 0x2000, "Audio output enabled after release")
            else:
                check(
                    not sm and (ctrl & 31) == 5 and (pad & 0x22200) == 0x2000,
                    "Expected PIO stopped and SIO low",
                )
        check(Path(tmp, "app").read_bytes() == image, "Running image differs")
        if path == SILENT:
            beats = []
            for name in ("one", "two"):
                magic, boot, beat, _, _, _, errors, _, uid, tag = struct.unpack(
                    "<8I8s48s", Path(tmp, name).read_bytes()
                )
                build = tag.split(b"\0")[0].decode()
                check(
                    magic == 0x48554231
                    and uid.hex().upper() == BOARDS[i][2]
                    and build == f"web-{BOARDS[i][0]}-{WORKBENCH}",
                    "Silent state mismatch",
                )
                beats.append(beat)
            check(beats[0] != beats[1], "No progress")
            print(i, build, "boot", boot, "beats", beats, "app errors", errors)
        print(i, "full flash image matches", len(image))


def main(action, slots="123"):
    check(
        action in ("baseline", "install", "replace", "ready", "restore", "handback"),
        "Unknown operation",
    )
    check(
        slots and set(slots) <= set("123") and len(set(slots)) == len(slots),
        "Invalid slot",
    )
    restoring = action in ("restore", "handback")
    print(time.asctime(time.gmtime()), "UTC", action, slots, "stop", closed())
    d = devices(restoring)
    payload(SILENT)
    with lock(PROBE) as fd:
        for i in map(int, slots):
            guard(restoring)
            if action == "install":
                verify(d, fd, i, SILENT)
            if action == "replace":
                # Preserve the last installed image as build/r30/previous before rebuilding.
                global TRIAL
                current = TRIAL
                try:
                    TRIAL = Path("build/r30/previous/r01.uf2")
                    verify(d, fd, i, TRIAL)
                finally:
                    TRIAL = current
            if action in ("install", "replace", "restore"):
                path = SILENT if restoring else TRIAL
                payload(path)
                registry()
                guard(restoring)
                with Control(d, 2) as c:
                    pins(c)
                    with bridge(d, c, i) as port:
                        identity(d, i, port)
                guard(restoring)
                with target.Route(d, fd, 45, i).owned() as route:
                    print(route.flash(path))
                time.sleep(0.45)
            verify(
                d,
                fd,
                i,
                TRIAL if action in ("install", "replace", "ready") else SILENT,
                restoring,
            )
        guard(restoring)
        with Control(d, 2) as c:
            pins(c)
            print(c.ask("STATUS"))
            print(c.ask("DIAG"))
            for i in BOARDS:
                print(c.ask(f"DIAG {i}"))
    registry()


if __name__ == "__main__":
    main(*sys.argv[1:])
