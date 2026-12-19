"""Assigned harness only. Exercise all three physical UARTs during read-only SWD."""

from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
from pathlib import Path
import binascii
import json
import math
import os
import struct
import tempfile
import time

from bench import BOARDS, PROBE, PROFILE, PANEL, WORKBENCH, bridge
from link import Control, choose, check, discover, fields, lock, run
from target import Route, ocd_args, parse_role, target_image

RATE = 300
SECONDS = 20


def pack(body):
    return body + struct.pack("<H", binascii.crc_hqx(body, 65535))


def packet(i, n, response=False):
    uid = bytes.fromhex(BOARDS[i][2]) if response else bytes(8)
    return pack(
        struct.pack("<BBI", 0x5A if response else 0xA5, i, n) + uid + bytes([i]) * 16
    )


def traffic(i, port, start):
    sent = corrupt = other = dup = garbage = 0
    received = set()
    buf = bytearray()
    port.timeout = 0.002
    while time.monotonic() < start + SECONDS + 0.5:
        now = time.monotonic()
        while sent < min(RATE * SECONDS, (now - start) * RATE):
            port.write(packet(i, sent))
            sent += 1
        buf.extend(port.read(max(port.in_waiting, 1)))
        while len(buf) >= 32:
            if buf[0] != 0x5A:
                garbage += 1
                del buf[0]
                continue
            data = bytes(buf[:32])
            if data != pack(data[:30]):
                corrupt += 1
                del buf[0]
                continue
            del buf[:32]
            (n,) = struct.unpack_from("<I", data, 2)
            if data != packet(i, n, True) or n >= sent:
                other += 1
            elif n in received:
                dup += 1
            else:
                received.add(n)
        if len(received) == RATE * SECONDS:
            break
    return dict(
        slot=i,
        sent=sent,
        received=len(received),
        missing=sent - len(received),
        corrupt=corrupt,
        wrong=other,
        duplicates=dup,
        extra_bytes=garbage + len(buf),
    )


def swd(d, fd, rate, start, image):
    if not rate:
        return []
    results = []
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "flash"
        for n in range(8):
            time.sleep(max(0, start + 1 + n * 2 - time.monotonic()))
            if time.monotonic() > start + SECONDS - 2:
                break
            with Route(d, fd, 4, 2).owned() as r:
                r.check()
                args = ocd_args(d.serial)
                args[-1] = args[-1].replace("speed 3000", "speed " + str(rate))
                try:
                    path.unlink(missing_ok=True)
                    out = run(
                        args
                        + [
                            "-c",
                            f"init; dump_image {path} 0x10000000 {len(image)}; shutdown",
                        ],
                        fd,
                        4,
                    )
                    results.append(
                        "match"
                        if "Error:" not in out and path.read_bytes() == image
                        else "mismatch"
                    )
                except Exception as e:
                    results.append(str(e)[-140:])
    return results


def main():
    d = choose(discover(), PROBE)
    with lock(PROBE) as fd, ThreadPoolExecutor(
        max_workers=4
    ) as pool, ExitStack() as stack:

        class Gate:
            def ask(self, line):
                with Control(d, 0.8) as current:
                    return current.ask(line)

        gate = Gate()
        c = gate
        if d.path == "3-1":
            check(
                fields(c.ask("VERSION"))["build"] == PROFILE
                and fields(c.ask("STATUS"))["slot"] == "0",
                "Wrong profile or busy",
            )
            ports = {}
            for i, (name, code, uid, _) in BOARDS.items():
                p = stack.enter_context(bridge(d, gate, i))
                p.write(b"?")
                check(
                    parse_role(d, i, p.read_until(size=80))
                    == f"slot={i} role={name} id={code} uid={uid}",
                    "Wrong board",
                )
                ports[i] = p
        else:
            raise RuntimeError("Unexpected USB path")
        ports[2].write(b"panel\n")
        version = ports[2].read_until(size=80)
        fixtures = {
            f"PANEL {rev}\n".encode(): name
            for rev, name in [(PANEL, "panel"), (WORKBENCH, "workbench")]
        }
        check(version in fixtures, "Expected B panel or workbench fixture")
        image = target_image(f"artifacts/probe-hub-{fixtures[version]}.uf2")
        for khz in (0, 1000, 3000):
            with Control(d, 0.8) as c:
                before = [fields(c.ask(f"DIAG {i}")) for i in ports]
            start = time.monotonic() + 0.05
            jobs = [pool.submit(traffic, i, p, start) for i, p in ports.items()]
            debug = pool.submit(swd, d, fd, khz, start, image)
            times = []
            timeouts = 0
            while time.monotonic() < start + SECONDS:
                t = time.monotonic()
                try:
                    with Control(d, 0.6) as c:
                        c.ask("STATUS")
                    times.append(1000 * (time.monotonic() - t))
                except Exception:
                    timeouts += 1
                time.sleep(0.095)
            rows = [job.result() for job in jobs]
            reads = debug.result()
            with Control(d, 0.8) as c:
                for i, row in enumerate(rows):
                    after = fields(c.ask(f"DIAG {i+1}"))
                    for k in ("rx", "tx", "errors", "overflow"):
                        row[k] = int(after[k]) - int(before[i][k])
            times.sort()
            print(
                json.dumps(
                    dict(
                        khz=khz,
                        seconds=SECONDS,
                        rate=RATE,
                        rows=rows,
                        swd=reads,
                        timeouts=timeouts,
                        queries=len(times),
                        over50=sum(t > 50 for t in times),
                        p99=round(times[math.ceil(0.99 * len(times)) - 1], 3),
                        worst=round(max(times), 3),
                    )
                ),
                flush=True,
            )


if __name__ == "__main__":
    main()
