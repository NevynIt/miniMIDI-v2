#!/usr/bin/env python3
"""Destructive RP2040 tests. Only on the operator-assigned Zero via USB."""

import argparse
from contextlib import contextmanager
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from link import (
    STATE,
    Control,
    Error,
    check,
    choose,
    child_guard,
    discover,
    fields,
    lock,
    run,
)
from target import Route, WATCHDOG, ocd, ocd_args, record_id, target_image, job

ELF = Path("build/probe-hub-target/hub_program.elf")
TIMEOUT = 15
log = []


def event(name, **values):
    row = dict(at=round(time.time(), 4), event=name, **values)
    log.append(row)
    print(json.dumps(row), flush=True)


class FixedProbe(Route):
    """Baseline only. Stock firmware always points at the debug header."""

    def check(self):
        check(
            self.d == choose(discover(), self.d.serial, "stock") and self.slot == 1,
            "Stock probe changed",
        )

    @contextmanager
    def owned(self):
        self.check()
        yield self


def sample(route, flash=True):
    with tempfile.TemporaryDirectory(dir="/tmp") as name:
        tmp = Path(name)
        cmd = f"dump_image {tmp}/state 0x20040000 88"
        if flash:
            cmd += f"; dump_image {tmp}/flash 0x10000000 {len(target_image(ELF))}"
        route.call(cmd)
        magic, boot, beat, rx, tx, seq, err, reason, uid, build = struct.unpack(
            "<8I8s48s", (tmp / "state").read_bytes()
        )
        check(magic == 0x48554231, "Missing SRAM marker")
        result = dict(
            uid=uid.hex().upper(),
            boot=boot,
            beat=beat,
            rx=rx,
            tx=tx,
            seq=seq,
            errors=err,
            reason=reason,
            build=build.rstrip(b"\0").decode(),
        )
        if flash:
            blob = (tmp / "flash").read_bytes()
            check(blob == target_image(ELF), "Unexpected target flash")
            result["sha256"] = hashlib.sha256(blob).hexdigest()
        record_id(STATE / (route.d.serial + ".slots.json"), route.slot, result["uid"])
        event("sample", slot=route.slot, **result)
        return result


def compare(before, after, reset=False):
    for k in ("uid", "build", "sha256"):
        if k in before and k in after:
            check(before[k] == after[k], f"Unexpected {k}")
    check((before["boot"] != after["boot"]) == reset, "Unexpected boot marker")
    check(before["beat"] != after["beat"], "Heartbeat stalled")


def launch(route, output):
    route.check()
    server = subprocess.Popen(
        ocd_args(route.d.serial, True)
        + ["-c", "gdb_memory_map disable; gdb_flash_program disable; init"],
        pass_fds=(route.fd,),
        preexec_fn=child_guard(),
        stdout=output,
        stderr=subprocess.STDOUT,
    )
    end = time.monotonic() + TIMEOUT
    while time.monotonic() < end:
        data = Path(output.name).read_text()
        if server.poll() is not None or "Error:" in data:
            break
        if "Listening on port 3333" in data:
            return server
        time.sleep(0.025)
    server.kill()
    server.wait()
    raise Error("OpenOCD failed to start: " + data[-800:])


def debug(route, interrupt=False):
    with tempfile.NamedTemporaryFile() as output:
        p = launch(route, output)
        try:
            if interrupt:
                p.kill()
                p.wait(TIMEOUT)
                return
            cmds = [
                "set confirm off",
                "set pagination off",
                "target extended-remote 127.0.0.1:3333",
                "hbreak *tick",
                "continue",
                "x/i $pc",
                "stepi",
                "x/i $pc",
                "delete breakpoints",
                "detach",
            ]
            out = run(
                ["gdb-multiarch", "-nx", "-batch", str(ELF)]
                + sum((["-ex", s] for s in cmds), []),
                route.fd,
                TIMEOUT,
            )
            pc = re.findall(r"=> (0x[0-9a-f]+)", out)
            check(
                len(pc) == 2
                and pc[0] != pc[1]
                and "Breakpoint 1," in out
                and "detached" in out,
                out,
            )
            event("gdb", slot=route.slot, pc=pc)
        finally:
            if p.poll() is None:
                p.terminate()
                try:
                    p.wait(2)
                except subprocess.TimeoutExpired:
                    p.kill()
                    p.wait()


def exercise(a):
    sn = a.serial.upper()
    d = choose(discover(), sn, "stock" if a.stock else "hub")
    check(
        d.path == a.port and (not a.stock or a.slots == 1),
        "Wrong assigned path or slot count",
    )
    event(
        "plan",
        transport=d.kind,
        slots=a.slots,
        rounds=a.rounds,
        timeout_s=TIMEOUT,
        target_bytes=len(target_image(ELF)),
        speed_khz=3000,
    )
    with lock(sn) as fd:
        route_type = FixedProbe if a.stock else Route
        routes = [route_type(d, fd, TIMEOUT, i + 1) for i in range(a.slots)]

        def snapshot(r):
            with r.owned():
                return sample(r)

        # Identify the whole set before the first erase. The SRAM helper
        # requires halted cores, so do this only at fixture commissioning.
        for r in routes:
            with r.owned():
                uid = job(r)
                record_id(STATE / (sn + ".slots.json"), r.slot, uid)
                event("commission", slot=r.slot, uid=uid)
        for r in routes:
            with r.owned():
                event("flash", result=r.flash(ELF))
        if a.slots == 1 and not a.stock:
            before = snapshot(routes[0])
            for i in (2, 3):
                with Control(d, TIMEOUT) as c:
                    c.ask(f"SELECT {i}")
                    try:
                        try:
                            c.ask(f"RESET {i}")
                        except Error as exc:
                            check(str(exc) == "ERR NO_TARGET", str(exc))
                        else:
                            raise Error("Empty slot unexpectedly answered")
                    finally:
                        c.ask("DESELECT")
            compare(before, snapshot(routes[0]))
            event("empty_slots", isolated=True)
        for k in range(a.rounds):
            for r in routes:
                before = {other.slot: snapshot(other) for other in routes if other != r}
                start = time.monotonic()
                with r.owned():
                    event("flash", result=r.flash(ELF))
                    first = sample(r)
                    if not a.stock:
                        with Control(d, TIMEOUT) as c:
                            event("diag", slot=r.slot, reply=c.ask("DIAG"))
                    debug(r)
                    compare(first, sample(r))
                    if a.stock:
                        r.call(WATCHDOG)
                    else:
                        with Control(d, TIMEOUT) as c:
                            event("reset", reply=c.ask(f"RESET {r.slot}"))
                    time.sleep(0.15)
                    second = sample(r)
                    compare(first, second, True)
                    debug(r, True)
                    if not a.stock:
                        with Control(d, TIMEOUT) as c:
                            try:
                                c.ask(f"SELECT {r.slot%3+1}")
                            except Error as exc:
                                check(exc.code == 3, "Missing busy response")
                            else:
                                raise Error("Stale session allowed switch")
                            event("force", reply=c.ask("RELEASE FORCE"))
                compare(second, snapshot(r))
                for other in routes:
                    if other != r:
                        compare(before[other.slot], snapshot(other))
                event(
                    "cycle",
                    slot=r.slot,
                    round=k + 1,
                    seconds=round(time.monotonic() - start, 4),
                )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--port", required=True)
    parser.add_argument("--stock", action="store_true")
    parser.add_argument("--slots", type=int, choices=(1, 3), default=1)
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--assigned", action="store_true", required=True)
    args = parser.parse_args()
    exercise(args)
    event("complete", cycles=sum(row["event"] == "cycle" for row in log))
