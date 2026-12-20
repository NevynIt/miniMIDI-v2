"""Commissioned C only. Reuse R29's unchanged probe and target safety checks."""

import contextlib
from hashlib import sha256
import struct
import os
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "r29"))
import guard as g
from guard import check, gate, utc, Control, bridge

ledger = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
claim = "3cf643696374"
build = root / "build/r45"


def assigned():
    gate()
    status = subprocess.check_output(
        ["python3", ledger, "status"], text=True
    ).splitlines()
    active = [l for l in status if l.startswith("Active ")]
    check(
        f"Active R45 by usb-descriptors ({claim})" in active, "R45 assignment changed"
    )
    check(any(l.startswith("R81 done ") for l in status), "R81 not released")
    # Other offline rounds may proceed. Refuse any other physical bench owner.
    for l in active:
        r = l.split()[1]
        if r == "R45":
            continue
        show = subprocess.check_output(
            ["python3", ledger, "show", r], text=True
        ).splitlines()
        check("Resources offline" in show, "Other physical allocation")
    for p in Path("/proc").glob("[0-9]*/cmdline"):
        try:
            args = p.read_bytes().split(b"\0")
        except OSError:
            continue
        check(
            not any(os.path.basename(a) == b"picotool" for a in args[:2]),
            "Another client",
        )
    gate()


def inspect(d, fd):
    g.inspect(d, fd)
    with tempfile.TemporaryDirectory() as work:
        for i in g.BOARDS:
            gate()
            f = Path(work) / str(i)
            with g.target.Route(d, fd, 8, i).owned() as r:
                r.call(f"dump_image {f} 0x40014020 48")
            pins = struct.unpack("<12I", f.read_bytes())[::2]
            check(not any(v & 0x2000 for v in pins), "shared lane driven")
            print(utc(), "slot", i, "GP4-9 released")


@contextlib.contextmanager
def session():
    assigned()
    with g.lock(g.PROBE) as fd:
        d = g.choose(g.link.discover(), g.PROBE)
        g.exclusive(d)
        print(utc(), "exclusive, registry matches, operator absent", d)
        with Control(d, 1) as c:
            g.idle(c)
        try:
            inspect(d, fd)
            assigned()
            yield d, fd
        finally:
            with Control(d, 1) as c:
                g.idle(c)
    print(utc(), "lock released", flush=True)


def descriptors(d, fd):
    # R19's exact raw descriptor hashes, from the running, verified workbench.
    expected = {
        (
            0x09E8,
            0x004E,
        ): "7a82bc946abedceb250c0d268bd2609eb2956ac6518c7646bc30d1ff399eea6c",
        (
            0xCAFE,
            0x4052,
        ): "0ada0f320fa9d1dd528553601e40ad7bcb61de7ede79e2aaa92462d9c62872e8",
    }
    gate()
    with tempfile.TemporaryDirectory() as work, g.target.Route(
        d, fd, 8, 3
    ).owned() as r:
        f = Path(work) / "tree"
        r.call(f"dump_image {f} 0x200008d0 10340")
        data = f.read_bytes()
        for i in range(1, 10):
            off = 1034 * i
            vid, pid, n = struct.unpack_from("<HHH", data, off)
            if (vid, pid) not in expected:
                continue
            desc = data[off + 10 : off + 10 + n]
            print(
                utc(),
                "C config",
                hex(vid),
                hex(pid),
                n,
                desc[8] * 2,
                "mA",
                sha256(desc).hexdigest(),
            )
            check(
                sha256(desc).hexdigest() == expected.pop((vid, pid)), "descriptor drift"
            )
            if vid == 0x09E8:
                print("APC endpoint fingerprint", desc[-34:].hex(), flush=True)
        check(not expected, "missing target")


if __name__ == "__main__":
    check(sys.argv[1:] == ["--inspect", claim], "Explicit authorized preflight only")
    with session():
        pass
