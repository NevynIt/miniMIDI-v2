"""Plan by default. Only a separate, live R72 assignment can run a physical shot.

Adapted from the R67 SRAM launcher. The offline path imports no probe driver.
"""

import argparse
import contextlib
import hashlib
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time
from decode import ABC, SIZE, TESTS, assignment, inspect

LAB = Path(__file__).resolve().parents[1]
OUT = LAB / "build/r71"
BASE = Path("/workspace/miniMIDI-v2/labs")
LEDGER = BASE / "orchestration/rounds/rounds.py"
IMAGE = "126a0395faa2ac589b0d025cf2cbc4a3b0e3c086ad49f9fd56b89f070ac1bd77"


def require(ok, why):
    if not ok:
        raise RuntimeError(why)


def gate():
    for s in Path("/tmp").glob("minimidi*/STOP"):
        if os.path.lexists(s):
            raise InterruptedError(str(s))


def live(claim):
    gate()
    status = subprocess.check_output(
        ["python3", LEDGER, "status"], text=True
    ).splitlines()
    require(
        f"Active R72 by audio-buffers ({claim})" in status,
        "Requires the separate live R72 assignment",
    )
    gate()


def image():
    elf = OUT / "pico/release.elf"
    binary = elf.with_suffix(".bin").read_bytes()
    require(
        hashlib.sha256(binary).hexdigest() == IMAGE, "Review the rebuilt image first"
    )
    nm = subprocess.check_output(["arm-none-eabi-nm", "-S", elf], text=True)
    symbols = {
        a[-1]: (int(a[0], 16), int(a[1], 16))
        for a in map(str.split, nm.splitlines())
        if len(a) == 4
    }
    uid, u = symbols["r71_uid"]
    trace, t = symbols["trace71"]
    require(
        u == 17
        and t == SIZE
        and 0x20000000 + len(binary)
        <= uid
        < uid + u
        <= trace
        < trace + t
        <= 0x20040000,
        "SRAM range",
    )
    print("RP2040 SRAM", len(binary), "bytes", IMAGE)
    return binary, uid, trace


def plan(observers, tests, reverse):
    commands = []
    for w in observers:
        x = ABC.replace(w, "")[int(reverse)]
        for t in tests:
            cmd = f"71{w}{x}{len(commands)+1:02d}{t}"
            assignment(cmd)
            commands.append(cmd)
    return commands


def ask(port, line):
    gate()
    port.write(line.encode() + b"\n")
    row = port.read_until(size=500)
    require(row.endswith(b"\n"), f"No answer for {line}")
    return row.decode().strip()


def snapshot(g, d, fd, folder, addr, cmd, source="R72 pins", loaded=False, fault=None):
    folder.mkdir()
    stats = {}

    class ShortControl:
        def ask(self, line):
            with g.Control(d, 2) as c:
                return c.ask(line)

    with contextlib.ExitStack() as stack:
        ports = {}
        c = ShortControl()
        for i, b in g.BOARDS.items():
            g.identity(d, c, i)
            port = ports[i] = stack.enter_context(g.bridge(d, c, i))
            require(
                ask(port, "info") == f"R71 idle {b[0]} {b[2]} hz=120000000",
                "Unexpected image",
            )
        try:
            if loaded:
                for port in ports.values():
                    require(ask(port, "load") == "LOAD", "Traffic not armed")
            # Even with A observing, B and C must be waiting before FS.
            for i in (3, 2):
                require(ask(ports[i], cmd) == "ARM", "Arm failed")
            with fault.during(g, d, fd, folder) if fault else contextlib.nullcontext():
                require(ask(ports[1], cmd) == "ARM", "Clock arm failed")
                time.sleep(0.025)
            for i, p in ports.items():
                b = g.BOARDS[i][0]
                answer = ask(p, "stats")
                require(answer.startswith(f"R71 {b} {cmd} "), answer)
                stats[b] = {
                    k: int(v) for k, v in (a.split("=") for a in answer.split()[3:])
                }
            if fault:
                fault.after(g, d, fd, folder, addr, ports)
        finally:
            for p in ports.values():
                p.write(b"!")
            for p in ports.values():
                require(p.read_until(size=80) == b"IDLE\n", "Failed to release")
    manifest = dict(
        source=source, command=cmd, boards=stats, image=IMAGE, loaded=loaded
    )
    if fault:
        manifest["interruption"] = fault.record
    (folder / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    raw = {}
    for i, b in g.BOARDS.items():
        gate()
        dest = folder / b[0]
        # A reset case froze this sender's bytes before returning it to flash.
        if i in ports:
            with g.target.Route(d, fd, 15, i).owned() as route:
                route.call(f"dump_image {dest} {addr:#x} {SIZE}")
        raw[b[0]] = dest.read_bytes()
    report = inspect(manifest, raw)
    (folder / "analysis.json").write_text(json.dumps(report, indent=2) + "\n")
    print(
        cmd,
        report["status"],
        report.get("reason", ""),
        report.get("local_multi", "-"),
        flush=True,
    )
    require(
        not any(t["oe"] or t["audio"] for t in stats.values()),
        "Unexpected driver state",
    )
    return report


def physical(claim, cmds, data, loaded=False, faults=None):
    live(claim)
    guard = BASE / "usb-descriptors/r29"
    require(
        hashlib.sha256((guard / "guard.py").read_bytes()).hexdigest()
        == "d3775761459a367de1e3a87e381995e226c1dcde88961c5392827278280f92d4",
        "Review guard changes",
    )
    sys.path.insert(0, str(guard))
    import guard as g

    def stop(*args):
        raise InterruptedError("Cancelled")

    signal.signal(signal.SIGTERM, stop)
    binary, uid, addr = data
    folder = Path(tempfile.mkdtemp(prefix="rotation-", dir=OUT))
    print(folder, flush=True)
    with g.lock(g.PROBE) as fd:
        live(claim)
        device = g.choose(g.link.discover(), g.PROBE)
        g.exclusive(device)
        with g.Control(device, 2) as c:
            g.idle(c)
            for msg in ("STATUS", "INFO", "VERSION", "PINS 1", "PINS 2", "PINS 3"):
                print(c.ask(msg))
        touched = []
        try:
            g.inspect(device, fd)
            for i in (3, 2, 1):
                live(claim)
                touched.append(i)
                g.launch(device, fd, i, binary, uid)
            for cmd in cmds:
                live(claim)
                fault = faults.get(cmd) if faults else None
                snapshot(
                    g, device, fd, folder / cmd, addr, cmd, loaded=loaded, fault=fault
                )
                if fault:
                    live(claim)
                    fault.restore(g, device, fd, binary, uid)
            # Separate UART-bridge counters at the end of SRAM traffic from
            # those observed after the watchdog return to flash.
            with g.Control(device, 2) as c:
                g.idle(c)
        finally:
            signal.signal(signal.SIGTERM, signal.SIG_IGN)
            signal.signal(signal.SIGINT, signal.SIG_IGN)
            g.cleaning = True
            failures = []
            try:
                for i in reversed(touched):
                    try:
                        with g.target.Route(device, fd, 15, i).owned() as route:
                            route.call("halt; " + g.target.WATCHDOG)
                    except Exception as e:
                        failures.append(str(e))
                if touched:
                    time.sleep(4.5)
                    g.inspect(device, fd)
                    # Check actual pad enables as well as both PIO blocks.
                    with tempfile.TemporaryDirectory() as tmp:
                        for i, board in g.BOARDS.items():
                            path = Path(tmp) / board[0]
                            with g.target.Route(device, fd, 10, i).owned() as route:
                                route.call(f"dump_image {path} 0x40014020 48")
                            pins = path.read_bytes()
                            require(len(pins) == 48, "Short GP4..9 read")
                            require(
                                not any(pins[j] & 32 for j in range(1, 48, 8)),
                                "GP4..9 still enabled",
                            )
                            print(g.utc(), board[0], "GP4..9 OE clear")
            finally:
                with g.Control(device, 2) as c:
                    g.idle(c)
            require(not failures, failures)
    print(g.utc(), "probe released")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--r72", metavar="LIVE_CLAIM")
    parser.add_argument("--observer", choices=list(ABC))
    parser.add_argument("--reverse", action="store_true")
    parser.add_argument("--load", action="store_true")
    parser.add_argument("tests", nargs="*")
    args = parser.parse_args()
    gate()
    tests = args.tests or ["missed", "exact", "aligned", "g32"]
    require(all(t in TESTS for t in tests), TESTS)
    cmds = plan(args.observer or "CBA", tests, args.reverse)
    data = image()
    for cmd in cmds:
        w, x, y, t = assignment(cmd)
        print(cmd, "A clocks,", w, "observes", x, "and", y, t)
    if args.r72 is None:
        print("Offline plan only")
        return
    # Observed ~42 s for 18 complete readbacks. Keep one loading below
    # the 240 s watchdog return even for a full 3 x 18 rotation.
    require(len(cmds) <= 54, "Split the list to fit the 240 s SRAM lifetime")
    physical(args.r72, cmds, data, args.load)


if __name__ == "__main__":
    main()
