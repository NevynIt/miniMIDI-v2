#!/usr/bin/env python3
"""Exercise real, assigned Zero USB re-enumeration and return to the hub build."""

import argparse
import time
from pathlib import Path
from hil import check, choose, Control, event, discover, fields, lock, run
from update import Updater, image


def exercise(a):
    sn = a.serial.upper()
    profiles = ["rescue", "hub", "diagnostic", "hub"]
    plans = {
        name: image(Path("artifacts/zero") / f"probe-hub-zero-{name}.uf2")
        for name in profiles
    }
    event("plan", port=a.port, rounds=a.rounds, timeout_s=20, profiles=profiles)
    with lock(sn) as fd:

        def inspect():
            d = choose(discover(), sn)
            check(d.path == a.port, "Unexpected physical port")
            with Control(d, 3) as c:
                diag = fields(c.ask("DIAG"))
                st = fields(c.ask("STATUS"))
                check(
                    all(st[k] == "0" for k in ("slot", "active", "pending", "queued")),
                    "Probe is busy",
                )
                check(
                    diag["oe"] == diag["pulls"] == "00000000",
                    "Signals must be released",
                )
                check(int(diag["stack_free"]) >= 512, "Insufficient stack margin")
                event(
                    "idle",
                    addr=d.addr,
                    serial=d.serial,
                    ports=d.ports,
                    build=fields(c.ask("VERSION"))["build"],
                    diag=diag,
                )
            return d

        d = inspect()
        # Run the same reboot and discovery flow the CLI exposes.
        message = run(["host/probe", "--serial", sn, "selftest"], fd, 5)
        check("OK SELFTEST" in message, "Self-test failed")
        with Control(d, 3) as c:
            ack = fields(c.ask("REBOOT"))
            check(ack["serial"] == sn, "REBOOT identity mismatch")
        u = Updater(sn, fd, 20)
        u.wait(
            lambda devices: any(
                x.path == a.port
                and x.addr != d.addr
                and x.serial == sn
                and len(x.ports) == 4
                for x in devices
            ),
            "reboot",
        )
        d = inspect()
        for i in range(a.rounds):
            for name in profiles:
                plan = plans[name]
                start = time.monotonic()
                u = Updater(sn, fd, 20)
                u.start(d, plan=plan)
                boot = u.wait(u.at_port, "ROM")
                event("rom", path=boot.path, addr=boot.addr, stage=u.record["stage"])
                # Simulate the old process going away after its persisted handoff.
                # A fresh updater must derive routing solely from the saved journal.
                fresh = Updater(sn, fd, 20)
                result = fresh.finish(plan, recover=(name == "rescue"))
                event(
                    "return",
                    round=i + 1,
                    result=result,
                    seconds=round(time.monotonic() - start, 3),
                )
                d = inspect()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assigned", action="store_true", required=True)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--port", required=True)
    parser.add_argument("--rounds", type=int, default=2)
    exercise(parser.parse_args())
