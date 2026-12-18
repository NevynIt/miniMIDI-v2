#!/usr/bin/env python3
"""Compare SYSRESETREQ and the watchdog on the assigned stock probe, after hil.py."""

import argparse
import subprocess
import tempfile
import time
from hil import (
    FixedProbe,
    WATCHDOG,
    check,
    choose,
    compare,
    discover,
    event,
    launch,
    lock,
    sample,
)


def compare_resets(a):
    d = choose(discover(), a.serial, "stock")
    check(d.path == a.port, "Wrong port")
    event(
        "plan",
        transport=d.kind,
        rounds=a.rounds,
        speed_khz=3000,
        timeout_s=15,
        settle_ms=200,
    )
    with lock(d.serial) as fd, FixedProbe(d, fd, 15, 1).owned() as r:
        previous = sample(r)
        with tempfile.NamedTemporaryFile() as output:
            server = launch(r, output)
            try:
                # A second prepare is inert and must fail even during silence.
                for i in range(a.rounds):
                    p = subprocess.run(
                        ["host/probe", "--serial", d.serial, "prepare"],
                        capture_output=True,
                        timeout=5,
                    )
                    check(
                        p.returncode == 3
                        and b"BUSY" in p.stderr
                        and server.poll() is None,
                        "Lost exclusivity",
                    )
                    event("competing", round=i + 1, result="BUSY")
            finally:
                server.kill()
                server.wait(5)
        compare(previous, sample(r))
        for i in range(a.rounds):
            for name, cmd in [
                ("sysresetreq", "reset_config none; reset run"),
                ("watchdog", WATCHDOG),
            ]:
                try:
                    start = time.monotonic()
                    r.call(cmd)
                    elapsed = round((time.monotonic() - start) * 1000, 3)
                    time.sleep(0.2)
                    states = r.call(
                        "echo [rp2040.core0 curstate]; echo [rp2040.core1 curstate]"
                    )
                    check(
                        states.splitlines().count("running") == 2,
                        "Cores did not return",
                    )
                    current = sample(r)
                    compare(previous, current, True)
                    time.sleep(0.05)
                    live = sample(r, False)
                    compare(current, live)
                    previous = live
                    event(
                        "reset_result",
                        round=i + 1,
                        method=name,
                        ok=True,
                        cores_running=2,
                        host_ms=elapsed,
                    )
                except Exception as e:
                    event(
                        "reset_result", round=i + 1, method=name, ok=False, error=str(e)
                    )
                    # Return the same assigned board to the known test firmware.
                    r.call(WATCHDOG)
                    time.sleep(0.2)
                    previous = sample(r)
                    compare(previous, sample(r, False))
                    event("watchdog_recovered", boot=previous["boot"])


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--assigned", action="store_true", required=True)
    p.add_argument("--serial", required=True)
    p.add_argument("--port", required=True)
    p.add_argument("--rounds", type=int, default=5)
    compare_resets(p.parse_args())
