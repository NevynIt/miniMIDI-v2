#!/usr/bin/env python3
"""Replay the RP2040 watchdog procedure through the stock probe's DAP interface.
This tests the target register sequence independently of the hub's PIO driver.
"""

import argparse
import struct
import time
import usb.core
import usb.util
from hil import FixedProbe, check, choose, compare, discover, event, lock, sample


def swd_reset(d):
    dev = usb.core.find(
        idVendor=0x2E8A, idProduct=0xC, bus=int(d.bus), address=int(d.addr)
    )
    check(dev and dev.serial_number == d.serial, "Stock probe changed")

    def exchange(packet):
        dev.write(4, packet, 1000)
        data = bytes(dev.read(0x85, 64, 1000))
        check(
            data[0] == packet[0] and data[1] == (1 if packet[0] in (2, 5) else 0),
            f"{packet.hex()} -> {data.hex()}",
        )
        return data[2:]

    def reg(req, val=None):
        data = b"" if val is None else struct.pack("<I", val)
        reply = exchange(bytes([5, 0, 1, req]) + data)
        check(reply[0] == 1, f"SWD access failed {req}: {reply.hex()}")
        return int.from_bytes(reply[1:5], "little")

    usb.util.claim_interface(dev, 0)
    try:
        exchange(b"\x02\x01")
        exchange(b"\x11" + struct.pack("<I", 1_000_000))
        exchange(b"\x04\x00\x40\x00\x00\x00")
        exchange(b"\x13\x00")
        # Dormant activation, SWD line reset and multidrop TARGETSEL.
        alert = struct.pack("<IIII", 0x6209F392, 0x86852D95, 0xE3DDAFE9, 0x19BC0EA2)
        exchange(bytes([0x12, 208]) + b"\xff" * 7 + b"\xbc\xe3\xff" + alert)
        exchange(bytes([0x12, 12]) + b"\xa0\x01")
        exchange(bytes([0x12, 72]) + b"\xff" * 8 + b"\x00")
        select = 0x01002927
        exchange(
            bytes([0x1D, 3, 8, 0x99, 0x85, 41])
            + struct.pack("<IBB", select, select.bit_count() & 1, 0)
        )
        ident = reg(2)
        check(ident == 0x0BC12477, f"Unexpected DPIDR {ident:#x}")
        reg(0, 0x1E)
        reg(8, 0)
        reg(4, 0x50000000)
        for _ in range(64):
            if reg(6) & 0xA0000000 == 0xA0000000:
                break
        else:
            raise RuntimeError("DP power-up failed")
        reg(1, 0x23000052)
        for addr, value in [
            (0x40058000, 0),
            (0x4005801C, 0),
            (0x40010008, 0x1FFFC),
            (0x40058004, 20000),
            (0x40058000, 0x40000000),
        ]:
            reg(5, addr)
            reg(13, value)
            reg(14)
    finally:
        try:
            exchange(b"\x03")
        finally:
            usb.util.dispose_resources(dev)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--assigned", action="store_true", required=True)
    p.add_argument("--serial", required=True)
    p.add_argument("--port", required=True)
    p.add_argument("--rounds", type=int, default=5)
    a = p.parse_args()
    d = choose(discover(), a.serial, "stock")
    check(d.path == a.port, "Unexpected port")
    event(
        "plan",
        transport=d.kind,
        rounds=a.rounds,
        command_timeout_ms=1000,
        speed_khz=1000,
    )
    with lock(d.serial) as fd, FixedProbe(d, fd, 15, 1).owned() as r:
        before = sample(r)
        for i in range(a.rounds):
            r.check()
            start = time.monotonic()
            swd_reset(d)
            ms = (time.monotonic() - start) * 1000
            time.sleep(0.15)
            after = sample(r)
            compare(before, after, True)
            event("watchdog", slot=1, ms=round(ms, 3), boot=after["boot"])
            before = after
