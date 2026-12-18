#!/usr/bin/env python3
"""Test deferred CMSIS-DAP packets with PyUSB. Requires the hub and SWD fixture."""

import argparse
from hil import (
    Control,
    Route,
    check,
    choose,
    compare,
    discover,
    event,
    fields,
    lock,
    sample,
)


def run(d, slots, rounds):
    import usb.core
    import usb.util

    with lock(d.serial) as fd:
        for turn in range(rounds):
            first = turn % slots + 1
            second = first % 3 + 1

            def snapshot(slot):
                with Route(d, fd, 10, slot).owned() as r:
                    return sample(r)

            prior = {i: snapshot(i) for i in range(1, slots + 1)}
            with Control(d, 2) as c:
                c.ask(f"SELECT {first}")
                probe = usb.core.find(
                    idVendor=0x2E8A, idProduct=0xC, bus=int(d.bus), address=int(d.addr)
                )
                check(probe and probe.serial_number == d.serial, "USB changed")
                try:
                    usb.util.claim_interface(probe, 0)
                    probe.write(0x01, b"\x02\x01", timeout=1000)
                    check(
                        bytes(probe.read(0x81, 64, 1000))[:2] == b"\x02\x01",
                        "No DAP session",
                    )
                    # Each deferred packet contains a line-reset sequence.
                    for _ in range(5):
                        probe.write(1, b"\x7e\x01\x12\x38" + b"\xff" * 7, 1000)
                    st = fields(c.ask("STATUS"))
                    check(
                        st["queued"] == "5" and st["active"] == "1",
                        "Expected five deferred requests",
                    )
                finally:
                    usb.util.dispose_resources(probe)
                a = fields(c.ask("DIAG"))
                c.ask("RELEASE FORCE")
                c.ask(f"SELECT {second}")
                b = fields(c.ask("DIAG"))
                check(
                    int(b["stale"]) - int(a["stale"]) == 5
                    and a["packets"] == b["packets"],
                    "Stale work executed",
                )
                c.ask("DESELECT")
            for i in prior:
                compare(prior[i], snapshot(i))
            event("discard", from_slot=first, to_slot=second, discarded=5)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--assigned", action="store_true", required=True)
    p.add_argument("--serial", required=True)
    p.add_argument("--port", required=True)
    p.add_argument("--slots", type=int, choices=(1, 3), default=1)
    p.add_argument("--rounds", type=int, default=10)
    a = p.parse_args()
    d = choose(discover(), a.serial)
    check(d.path == a.port, "Unexpected port")
    run(d, a.slots, a.rounds)
