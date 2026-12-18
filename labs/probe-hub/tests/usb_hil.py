#!/usr/bin/env python3
"""Measure real hub control during slot 1 SWD without requiring serial wires."""

import argparse
from contextlib import ExitStack
import time
import serial
from hil import (
    ELF,
    Control,
    Route,
    check,
    choose,
    compare,
    debug,
    discover,
    event,
    fields,
    lock,
    sample,
)
from streams import run_window


def line_coding(d):
    # Opening and changing each tty must leave the external pairs released.
    with ExitStack() as stack:
        ports = [
            stack.enter_context(serial.Serial(path, 115200, exclusive=True, timeout=1))
            for path in d.ports[1:]
        ]
        with Control(d, 2) as c:
            # A disabled PL011 can still report its last rounded hardware
            # divisor (115207). Untouched ports must retain that exact value.
            time.sleep(0.05)
            expected = [int(fields(c.ask(f"DIAG {i}"))["baud"]) for i in (1, 2, 3)]
            for n, p in enumerate(ports, 1):
                for rate in (57600, 115200):
                    p.baudrate = rate
                    time.sleep(0.05)
                    rows = [fields(c.ask(f"DIAG {i}")) for i in (1, 2, 3)]
                    rates = [int(r["baud"]) for r in rows]
                    check(all(r["enabled"] == "0" for r in rows), "UART enabled")
                    expected[n - 1] = rate
                    check(rates == expected, f"Expected {expected}, got {rates}")
                    diag = fields(c.ask("DIAG"))
                    check(diag["oe"] == diag["pulls"] == "00000000", "Driven signals")
                    event(
                        "rates",
                        changed=n,
                        baud=rates,
                        oe=diag["oe"],
                        pulls=diag["pulls"],
                    )


def exercise(a):
    d = choose(discover(), a.serial)
    check(d.path == a.port, "Wrong port")
    with lock(d.serial) as fd:
        with Control(d, 2) as c:
            build = fields(c.ask("VERSION"))["build"]
            profile = fields(c.ask("INFO"))["profile"]
            check(
                (profile == "loopback") == a.loopback, "Loopback profile/flag mismatch"
            )
            state = fields(c.ask("STATUS"))
            check(
                all(state[k] == "0" for k in ("active", "slot", "queued", "pending")),
                "Hub busy",
            )
            initial = fields(c.ask("DIAG"))
            event(
                "plan",
                build=build,
                rounds=a.rounds,
                seconds=a.seconds,
                control_budget_ms=50,
                diag=initial,
            )
        line_coding(d)

        def work():
            for i in range(a.rounds):
                with Route(d, fd, 15, 1).owned() as r:
                    event("flash", result=r.flash(ELF))
                    first = sample(r)
                    debug(r)
                    compare(first, sample(r))
                    with Control(d, 2) as c:
                        event("reset", reply=c.ask("RESET 1"))
                    time.sleep(0.15)
                    compare(first, sample(r), True)
                event("cycle", round=i + 1)

        slots = [1, 2, 3] if a.loopback else []
        try:
            if slots:
                with Control(d, 2) as c:
                    for n in slots:
                        c.ask(f"UART {n} ON")
                    diag = fields(c.ask("DIAG"))
                    check(
                        diag["oe"] == diag["pulls"] == "00000000",
                        "External pins driven",
                    )
                    event("internal", diag=diag)
            run_window(
                d,
                slots,
                a.seconds,
                {str(n): None for n in slots},
                stall=a.stall,
                work=work,
                selected=1,
            )
        finally:
            if slots:
                with Control(d, 2) as c:
                    for n in slots:
                        c.ask(f"UART {n} OFF")
        with Control(d, 2) as c:
            diag = fields(c.ask("DIAG"))
            check(diag["oe"] == diag["pulls"] == "00000000", "Signals left enabled")
            for key in ["faults", "stale", "rejects", "mounts"]:
                check(initial[key] == diag[key], f"Unexpected {key}")
            event("complete", diag=diag)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--assigned", action="store_true", required=True)
    p.add_argument("--serial", required=True)
    p.add_argument("--port", required=True)
    p.add_argument("--rounds", type=int, default=5)
    p.add_argument("--seconds", type=int, default=15)
    p.add_argument("--loopback", action="store_true")
    p.add_argument("--stall", action="store_true")
    a = p.parse_args()
    check(not a.stall or a.loopback, "Only stall on internal loopback")
    check(a.rounds >= 1 and a.seconds >= 5, "Bad load")
    exercise(a)
