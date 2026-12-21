"""R67 only. Based on R38's SRAM loader. No flash programming or USB control API."""

import contextlib
import hashlib
import json
from pathlib import Path
import signal
import struct
import subprocess
import sys
import tempfile
import time

LAB = Path(__file__).resolve().parents[1]
OUT = LAB / "build/r67"
LEDGER = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
CLAIM = "a750457a895e"
SHA = "3ea103ee3b9b4504b5eeb3f451835c9ff0a48cc09047d39937105ac98813f5b4"
# R29's lock, UID, pin and SWD guard. Import changes cwd, no device access.
guard = Path("/workspace/miniMIDI-v2/labs/usb-descriptors/r29")
if (
    hashlib.sha256((guard / "guard.py").read_bytes()).hexdigest()
    != "d3775761459a367de1e3a87e381995e226c1dcde88961c5392827278280f92d4"
):
    raise ValueError("review changed guard")
sys.path.insert(0, str(guard))
import guard as g
from guard import check


def live():
    g.gate()
    state = subprocess.check_output(
        ["python3", LEDGER, "status"], text=True
    ).splitlines()
    check(f"Active R67 by audio-buffers ({CLAIM})" in state, "R67 inactive")
    g.gate()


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
    elf = OUT / "pico/release.elf"
    blob = elf.with_suffix(".bin").read_bytes()
    check(hashlib.sha256(blob).hexdigest() == SHA, "Image changed")
    nm = subprocess.check_output(["arm-none-eabi-nm", "-S", elf], text=True)
    s = {a[-1]: int(a[0], 16) for a in map(str.split, nm.splitlines()) if len(a) > 2}
    check(
        0x20000000 + len(blob)
        <= s["r67_uid"]
        < s["r67_uid"] + 17
        <= s["__bss_start__"]
        <= s["receipt67"]
        < s["receipt67"] + 224
        <= s["listen67"]
        < s["listen67"] + 4224
        <= s["sample67"]
        < s["sample67"] + 115200
        <= s["__bss_end__"]
        <= s["__StackBottom"]
        == 0x20040000
        and s["__StackTop"] == 0x20042000,
        "SRAM range",
    )
    print("SRAM image", SHA, len(blob))
    return blob, s


def stop(*args):
    raise InterruptedError("Cancelled")


class ShortControl:
    # Let the SWD selector use control CDC between UART exchanges.
    def __init__(self, d):
        self.d = d

    def ask(self, line):
        with g.Control(self.d, 2) as c:
            return c.ask(line)


def ask(port, line):
    g.gate()
    port.write(line.encode() + b"\n")
    raw = port.read_until(size=500)
    check(raw.endswith(b"\n"), f"No reply {line} {raw!r}")
    return raw.decode().strip()


def snapshot(d, fd, folder, s, mode):
    live()
    ports = {}
    reports = {}
    folder.mkdir()
    with contextlib.ExitStack() as stack:
        c = ShortControl(d)
        for i, b in g.BOARDS.items():
            g.identity(d, c, i)
            p = ports[i] = stack.enter_context(g.bridge(d, c, i))
            check(
                ask(p, "info") == f"R67 idle {b[0]} {b[2]} hz=120000000", "Wrong image"
            )
        try:
            proof = {}
            if mode == "recover":
                # A spent queue must reject a second arm without a new
                # numbered flight and a new authorization.
                for i in (3, 2, 1):
                    check(ask(ports[i], "R67-recover") == "REJECT", "reused grant")
                print(g.utc(), "No grant, all three arms rejected")
            if mode not in ("base", "missed"):
                for i in (3, 2, 1):
                    check(ask(ports[i], "sync-" + mode) == "TRAIN", "training failed")
                time.sleep(0.025)
                for i, p in ports.items():
                    msg = ask(p, "proof")
                    print(g.utc(), msg)
                    role = g.BOARDS[i][0]
                    check(msg.startswith(f"ACK {role} {mode} "), "proof missing")
                    proof[role] = {
                        k: int(v) for k, v in (x.split("=") for x in msg.split()[3:])
                    }
                (folder / "proof.json").write_text(json.dumps(proof, indent=2) + "\n")
                check(
                    all(v["ready"] and not v["oe"] for v in proof.values()),
                    "sync failed",
                )
            for i in (3, 2):
                check(ask(ports[i], "R67-" + mode) == "ARM", "Follower did not arm")
            if mode in ("halt", "haltbad"):
                with g.target.Route(d, fd, 5, 2).owned() as route:

                    def trace(tag):
                        return (
                            f"dump_image {folder/tag} 0xe000edf0 4; "
                            f'dump_image {folder/(tag+"trigger")} 0x50000048 4; '
                            f'dump_image {folder/(tag+"capture")} 0x50000008 4; '
                            f'dump_image {folder/(tag+"status")} 0x40014028 4'
                        )

                    route.call("halt; wait_halt 400; " + trace("before"))
                    check(ask(ports[1], "R67-" + mode) == "ARM", "Clock did not arm")
                    time.sleep(0.025)
                    g.gate()
                    route.call("wait_halt 400; " + trace("after") + "; resume")
            else:
                check(ask(ports[1], "R67-" + mode) == "ARM", "Clock did not arm")
            time.sleep(0.022)
            for i, p in ports.items():
                answer = ask(p, "stats")
                role = g.BOARDS[i][0]
                print(g.utc(), answer)
                check(answer.startswith(f"R67 {role} {mode} "), "bad capture")
                row = reports[role] = {
                    k: int(v) for k, v in (x.split("=") for x in answer.split()[3:])
                }
                check(
                    row["size"] in (115200, 15000, 32000)
                    and row["audio"] == 0
                    and row["ctrl"] == 7
                    and row["pad"] & 128 == 0
                    and row["accepted"] == 7
                    and row["stale"] == 1,
                    "unexpected state",
                )
            if mode in ("halt", "haltbad"):
                for side in ("before", "after"):
                    for suffix in ("", "trigger", "capture", "status"):
                        key = side + suffix
                        reports["B"][key] = struct.unpack(
                            "<I", (folder / key).read_bytes()
                        )[0]
                print("stopped core", reports["B"])
            if mode == "reset":
                # Last test only. Sample GP5 before, during the halt, and
                # after actual watchdog reset of B. Retain the frozen bytes.
                with g.target.Route(d, fd, 8, 2).owned() as route:
                    t = time.monotonic_ns()
                    print(
                        route.call(
                            f"halt; wait_halt 400; dump_image {folder}/pre 0x40014028 4; "
                            f'dump_image {folder}/B {s["sample67"]:#x} 15000; '
                            f'dump_image {folder}/B.rx {s["listen67"]:#x} 4224; '
                            f'dump_image {folder}/B.ack {s["receipt67"]:#x} 224; '
                            f"sleep 20; dump_image {folder}/held 0x40014028 4"
                        )
                    )
                    elapsed = time.monotonic_ns() - t
                    t = time.monotonic_ns()
                    g.gate()
                    ports.pop(2)
                    print(route.call(g.target.WATCHDOG))
                    time.sleep(0.16)
                    print(route.call(f"dump_image {folder}/post 0x40014028 4"))
                    reports["B"].update(
                        halt_upper_ns=elapsed, reset_upper_ns=time.monotonic_ns() - t
                    )
                    for key in ("pre", "held", "post"):
                        reports["B"][key] = struct.unpack(
                            "<I", (folder / key).read_bytes()
                        )[0]
                    print("watchdog", reports["B"])
        finally:
            for p in ports.values():
                p.write(b"!")
            for p in ports.values():
                check(p.read_until(size=80) == b"IDLE\n", "release failed")
    (folder / "stats.json").write_text(json.dumps(reports, indent=2) + "\n")
    for i, b in g.BOARDS.items():
        g.gate()
        if mode == "reset" and i == 2:
            continue
        role = b[0]
        n = reports[role]["size"]
        with g.target.Route(d, fd, 15, i).owned() as route:
            path = folder / role
            route.call(
                f'dump_image {path} {s["sample67"]:#x} {n}; dump_image {path}.rx {s["listen67"]:#x} 4224; '
                f'dump_image {path}.ack {s["receipt67"]:#x} 224'
            )
            check(path.stat().st_size == n, "short capture")
            print(g.utc(), mode, role, hashlib.sha256(path.read_bytes()).hexdigest())


def run(d, fd, modes):
    blob, s = image()
    folder = Path(tempfile.mkdtemp(prefix="take-", dir=OUT))
    print("Trial", folder)
    touched = []
    try:
        for i in (3, 2, 1):
            live()
            touched.append(i)
            g.launch(d, fd, i, blob, s["r67_uid"])
        for mode in modes:
            snapshot(d, fd, folder / mode, s, mode)
            if mode == "reset":
                # B has already returned to its verified flash copy.
                with g.Control(d, 2) as c:
                    g.identity(d, c, 2)
                touched.remove(2)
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
    signal.signal(signal.SIGTERM, stop)

    modes = sys.argv[2:]
    check(
        3 <= len(sys.argv) <= 19
        and sys.argv[1] == CLAIM
        and len(set(modes)) == len(modes)
        and all(m.isalnum() and len(m) < 12 for m in modes)
        and "reset" not in modes[:-1],
        "R67 only",
    )
    image()
    with session() as pair:
        if modes != ["inspect"]:
            run(*pair, modes)
