"""One assigned R42 run. Use the pinned R41 exercises and R29 identity guards."""

from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

out = Path(__file__).resolve().parents[1] / "build/r42"
up = out / "up/r41"
sys.path[:0] = [str(up), str(up / "full"), str(out / "gen")]
import run as previous
from run import g, check, target, IDS, SILENT, LEDGER, program
import trial
import physical as full
from scan import snapshot

pins = {
    "control": (
        "90895319442f7ace471e145310a635ff958e7ff46dfc3a5a6cc205d98ad16f99",
        "2602f7f5216a3c0be2e0f3e6d6e2dd908b298a2cc58cb1b6a67b796e9f7e709d",
    ),
    "full": (
        "fce0910511c59a13da1a1729f7781fb99bc864d100aad936e6bb7015247883ca",
        "311e31950092f19e86f20ae20c19f10b2ce53381e407c8bbb27ffea953e1b681",
    ),
}


def live():
    g.gate()
    rows = subprocess.check_output(
        ["python3", LEDGER, "status"], text=True
    ).splitlines()
    check("Active R42 by audio-buffers (969e409454a7)" in rows, "R42 inactive")
    g.gate()


class Trace:
    """Log the two raw receipts before returning A's decision to the exercise."""

    def __init__(self, port):
        self.port = port
        self.buf = b""

    def write(self, cmd):
        g.gate()
        self.command = cmd.strip().decode()
        return self.port.write(cmd)

    def read_until(self, size):
        while True:
            g.gate()
            self.buf += self.port.read_until(size=size)
            if not self.buf.endswith(b"\n"):
                check(len(self.buf) < size, "short or malformed UART")
                return b""
            line, self.buf = self.buf, b""
            if not line.startswith(b"@"):
                return line
            print("TDM", self.command, line.decode().strip())

    def read_all(self):
        return self.port.read_all()

    @property
    def timeout(self):
        return self.port.timeout

    @timeout.setter
    def timeout(self, v):
        self.port.timeout = v


def pins_off(d, fd):
    with tempfile.TemporaryDirectory() as tmp:
        for i, board in g.BOARDS.items():
            path = Path(tmp) / board[0]
            with target.Route(d, fd, 10, i).owned() as route:
                route.call(f"dump_image {path} 0x40014020 48")
            data = path.read_bytes()
            check(
                len(data) == 48 and not any(data[j] & 32 for j in range(1, 48, 8)),
                "GP4..9 output active",
            )
            print(g.utc(), board[0], "GP4..9 OE clear")


def window(d, fd):
    with tempfile.TemporaryDirectory(dir="/dev/shm") as tmp:
        return snapshot(d, fd, Path(tmp))


def audit(d, fd, images):
    check(window(d, fd) == full.candidate, "B byte mismatch")
    print(g.utc(), "matched all 1458176 candidate bytes")
    for i, img in images.items():
        g.gate()
        with tempfile.TemporaryDirectory() as tmp, target.Route(
            d, fd, 20, i
        ).owned() as r:
            r.call(f"dump_image {tmp}/base 0x10000000 49152")
            read = Path(tmp, "base").read_bytes()
            expected = bytearray(img.read_bytes())
            if i == 2:
                expected[40960 : 40960 + 1536] = b"".join(
                    bytes([x]) * 256 for x in [0x41, 0x51, 0x73, 0x42, 0x52, 0x64]
                )
            check(read == expected, "unexpected flash slot " + str(i))
            print(g.utc(), "verified base and markers", i, full.sha(read))


def main():
    check(
        sys.argv[1:3] == ["--assigned", "969e409454a7"] and len(sys.argv) == 4,
        "R42 assignment only",
    )
    mode = sys.argv[3]
    live()
    images = {i: out / f"{mode}-{role}.bin" for i, role in enumerate("ABC", 1)}
    for i, img in images.items():
        digest = full.sha(img.read_bytes())
        check(
            digest == pins[mode][int(i != 1)] and g.BOARDS[i][2] == IDS[i - 1],
            "image or slot mismatch",
        )
        print(g.utc(), img.name, digest)
    with g.lock(g.PROBE) as fd:
        d = g.choose(g.link.discover(), g.PROBE)
        g.exclusive(d)
        print(g.utc(), d, "exclusive")
        with g.Control(d, 2) as c:
            g.idle(c)
            for cmd in ("STATUS", "INFO", "VERSION", "PINS 1", "PINS 2", "PINS 3"):
                print(c.ask(cmd))
        g.inspect(d, fd)
        pins_off(d, fd)
        if mode == "full":
            prior = window(d, fd)
            check(full.sha(prior) == full.before, "B staging area changed")
            backup = Path(tempfile.mkdtemp(prefix="r42-", dir="/dev/shm")) / "original"
            backup.write_bytes(prior)
            print("Temporary staging window", backup)
        touched = []
        started = False
        try:
            for i in (3, 2, 1):
                live()
                touched.append(i)
                program(d, fd, i, images[i])
            with g.Control(d, 2) as c:
                g.idle(c)
                with g.bridge(d, c, 1) as p:
                    live()
                    started = True
                    print(g.utc(), "BEGIN A UART only")
                    (trial if mode == "control" else full).exercise(Trace(p))
                    print(g.utc(), "END A UART only")
            (previous.readback if mode == "control" else audit)(d, fd, images)
        finally:
            signal.signal(signal.SIGTERM, signal.SIG_IGN)
            signal.signal(signal.SIGINT, signal.SIG_IGN)
            g.cleaning = True
            failures = []
            for i in reversed(touched):
                if i == 2 and mode == "full" and started:
                    try:
                        full.restore(d, fd, backup.read_bytes())
                    except Exception as exc:
                        print("Restore failure", exc)
                        failures.append(str(exc))
                try:
                    program(d, fd, i, SILENT)
                except Exception as exc:
                    failures.append(str(exc))
            time.sleep(4.5)
            try:
                g.inspect(d, fd)
                pins_off(d, fd)
                if mode == "full":
                    check(window(d, fd) == prior, "B staging restore")
                    backup.unlink()
                    backup.parent.rmdir()
            finally:
                with g.Control(d, 2) as c:
                    g.idle(c)
            check(not failures, str(failures))
    print(g.utc(), "released silent", mode)


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, previous.interrupt)
    main()
