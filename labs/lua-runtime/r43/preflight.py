"""Use the existing shared probe lock, attested slot map and silent application verifier."""

import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
labs = Path("/workspace/miniMIDI-v2/labs")
ledger = labs / "orchestration/rounds/rounds.py"
prior = labs / "usb-descriptors/r29"
if (
    hashlib.sha256((prior / "guard.py").read_bytes()).hexdigest()
    != "d3775761459a367de1e3a87e381995e226c1dcde88961c5392827278280f92d4"
):
    raise RuntimeError("Review updated bench guard")
sys.path.insert(0, str(prior))
import guard as g
from guard import check, target


def live():
    g.gate()
    state = subprocess.check_output(["python3", ledger, "status"], text=True)
    check(
        "Active R43 by lua-runtime (eae324b423a0)" in state.splitlines(),
        "R43 ownership",
    )
    g.gate()


def connect():
    live()
    d = g.choose(g.link.discover(), g.PROBE)
    g.exclusive(d)
    check(g.BOARDS[1] == ("A", 0, "5044187888936B1C", (26, 27, 28, 29)), "A changed")
    print(g.utc(), "exclusive, registry verified and operator absent", d)
    with g.Control(d, 2) as ctl:
        g.idle(ctl)
        for cmd in ("STATUS", "INFO", "VERSION", "PINS 1", "PINS 2", "PINS 3"):
            print(ctl.ask(cmd))
    return d


def pins(d, fd, i):
    g.gate()
    with (
        tempfile.TemporaryDirectory() as tmp,
        target.Route(d, fd, 10, i).owned() as route,
    ):
        path = Path(tmp) / "pad"
        route.call(f"dump_image {path} 0x40014000 176")
        data = path.read_bytes()
        check(len(data) == 176, "pad status")
        for pin in (*range(4, 10), *range(18, 22)):
            # OE-to-pad and peripheral function selection
            check(not data[8 * pin + 1] & 0x20, f"GP{pin} driven")
        print(g.utc(), g.BOARDS[i][0], "GP4-9 and 18-21 outputs disabled")
        return data


def inspect(d, fd):
    g.inspect(d, fd)
    for i in g.BOARDS:
        pins(d, fd, i)
    with g.Control(d, 2) as ctl:
        g.idle(ctl)


if __name__ == "__main__":
    live()
    with g.lock(g.PROBE) as fd:
        unit = connect()
        inspect(unit, fd)
