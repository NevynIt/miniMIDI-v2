#!/usr/bin/env python3
"""Exercise only explicitly wired UARTs. Install the SWD fixture with hil.py first."""

import argparse
import binascii
import json
import math
import multiprocessing as mp
import struct
import time
import serial
from hil import (
    ELF,
    STATE,
    Control,
    Error,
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


def frame(n, seq, uid=None):
    data = bytearray(struct.pack("<BBI", 0x5A if uid else 0xA5, n, seq))
    data.extend(bytes.fromhex(uid) if uid else bytes(8))
    data.extend((seq * 31 + n + i) & 255 for i in range(16))
    return bytes(data) + struct.pack("<H", binascii.crc_hqx(data, 0xFFFF))


def stream(d, n, uid, seconds, stall, q, paused=False):
    sent = good = bad = lost = 0
    pending = bytearray()
    last = -1
    try:
        with serial.Serial(
            d.ports[n], 115200, timeout=0.003, write_timeout=1, exclusive=True
        ) as p:
            check(choose(discover(), d.serial) == d, "Changed UART mapping")
            p.reset_input_buffer()
            start = time.monotonic()
            while True:
                elapsed = time.monotonic() - start
                if elapsed >= seconds and (last + 1 == sent or elapsed >= seconds + 1):
                    break
                while (
                    elapsed < seconds
                    and sent < min(seconds * 340, elapsed * 340 + 10)
                    and (sent - last <= 32 or paused or stall)
                ):
                    p.write(frame(n, sent))
                    sent += 1
                if stall and seconds / 2 <= elapsed < seconds / 2 + 1:
                    time.sleep(0.001)
                    continue
                pending.extend(p.read(max(1, p.in_waiting)))
                while len(pending) >= 32:
                    # Only the dedicated internal fixture echoes the original
                    # request. Wired tests always require a target ID and reply.
                    if pending[0] != (0x5A if uid else 0xA5) or pending[1] != n:
                        del pending[0]
                        bad += 1
                        continue
                    seq = struct.unpack_from("<I", pending, 2)[0]
                    if pending[:32] != frame(n, seq, uid) or seq <= last or seq >= sent:
                        del pending[0]
                        bad += 1
                        continue
                    lost += seq - last - 1
                    last = seq
                    good += 1
                    del pending[:32]
            # An unsupported framing or stalled host must never deadlock the other ports.
            q.put(
                dict(
                    slot=n,
                    sent_bytes=sent * 32,
                    verified_bytes=good * 32,
                    missing=sent - good,
                    gaps=lost,
                    corrupt_bytes=bad + len(pending),
                    stalled=stall,
                    intentional_pause=paused,
                    last_verified=last,
                )
            )
    except BaseException as e:
        q.put(dict(slot=n, error=str(e)))


def control_samples(d, seconds, q):
    # The additional observer takes only short, serialized CDC transactions.
    # Record the round trip of STATUS separately from serial open + INFO.
    measurements = []
    end = time.monotonic() + seconds
    try:
        while time.monotonic() < end:
            with Control(d, 1) as c:
                t = time.perf_counter_ns()
                st = fields(c.ask("STATUS"))
                measurements.append(
                    ((time.perf_counter_ns() - t) / 1e6, int(st["slot"]))
                )
            time.sleep(0.01)
        q.put((measurements, None))
    except BaseException as e:
        q.put((measurements, str(e)))


def traffic(d, slots, seconds, ids, stall, selected):
    ctx = mp.get_context("spawn")
    q = ctx.Queue()
    kids = [
        ctx.Process(
            target=stream,
            args=(
                d,
                n,
                ids[str(n)],
                seconds,
                stall and n == slots[-1],
                q,
                n == selected and ids[str(n)] is not None,
            ),
        )
        for n in slots
    ]
    results = ctx.Queue()
    kids.append(ctx.Process(target=control_samples, args=(d, seconds, results)))
    for kid in kids:
        kid.start()
    return kids, q, results


def run_window(d, slots, seconds, ids, stall=False, work=None, selected=None):
    event(
        "window",
        slots=slots,
        seconds=seconds,
        stall_last=stall,
        baud=115200 if slots else None,
        frames_per_s=340 if slots else 0,
        frame_bytes=32 if slots else 0,
        control_budget_ms=50,
        selected=selected,
    )
    with Control(d, 2) as c:
        before = {n: fields(c.ask(f"DIAG {n}")) for n in slots}
    kids, q, reports = traffic(d, slots, seconds, ids, stall, selected)
    try:
        if work:
            time.sleep(0.8)
            start = time.monotonic()
            work()
            duration = time.monotonic() - start
            event("work", slot=selected, seconds=duration)
            check(duration < seconds - 1.5, "Stress window ended before work completed")
        observations, failure = reports.get(timeout=seconds + 5)
        latency = sorted(v for v, _ in observations)
        overlapping = sum(n == selected for _, n in observations)
        event(
            "control",
            samples=len(latency),
            during_selection=overlapping,
            p99_ms=latency[math.ceil(0.99 * len(latency)) - 1] if latency else None,
            max_ms=max(latency, default=None),
            failure=failure,
            timeouts=int(failure is not None),
            over_50ms=sum(v > 50 for v in latency),
        )
        results = [q.get(timeout=5) for _ in slots]
        with Control(d, 2) as c:
            for r in results:
                n = r["slot"]
                end = fields(c.ask(f"DIAG {n}"))
                for k in ("overflow", "errors", "tx", "rx"):
                    r[k] = (int(end[k]) - int(before[n][k])) & 0xFFFFFFFF
                event("stream", **r)
        check(latency and not failure and max(latency) <= 50, "Control budget exceeded")
        check(not selected or overlapping, "Did not sample during SWD")
        for r in results:
            check("error" not in r, r.get("error", ""))
            check(r["sent_bytes"] >= seconds * 32 * 300, "Stream rate failure")
            if ids[str(r["slot"])] is None and not r["stalled"]:
                check(
                    r["sent_bytes"] == r["verified_bytes"] == r["tx"] == r["rx"],
                    "Loopback counters disagree",
                )
            if r["stalled"] or r["intentional_pause"]:
                check(
                    (r["last_verified"] + 1) * 32 >= r["sent_bytes"] - 1024,
                    "Stream failed to recover",
                )
            else:
                check(
                    not any(
                        r[k] for k in ("missing", "corrupt_bytes", "overflow", "errors")
                    ),
                    "Stream integrity failure",
                )
    finally:
        for kid in kids:
            kid.join(2)
            if kid.is_alive():
                kid.kill()
                kid.join()


def exercise(a):
    sn = a.serial.upper()
    d = choose(discover(), sn)
    check(d.path == a.port, "Wrong port")
    slots = list(range(1, a.slots + 1))
    ids = json.loads((STATE / (sn + ".slots.json")).read_text())
    check(all(ids.get(str(n)) for n in slots), "Run hil.py to commission each board")
    with lock(sn) as fd:
        try:
            with Control(d, 2) as c:
                for n in slots:
                    # Vary coding exclusively on this port before starting data.
                    for speed in (57600, 115200):
                        with serial.Serial(
                            d.ports[n], speed, timeout=1, exclusive=True
                        ):
                            time.sleep(0.05)
                            c.ask(f"UART {n} ON")
                            check(
                                abs(int(fields(c.ask(f"DIAG {n}"))["baud"]) - speed)
                                < speed / 100,
                                "Line coding did not take effect",
                            )
            run_window(d, slots, a.seconds, ids)
            run_window(d, slots, a.seconds, ids, True)
            if len(slots) == 3:
                for n in slots:
                    peers = [j for j in slots if j != n]

                    def snapshot(j):
                        with Route(d, fd, 15, j).owned() as r:
                            return sample(r)

                    before = {j: snapshot(j) for j in peers}

                    def work():
                        with Route(d, fd, 15, n).owned() as r:
                            r.flash(ELF)
                            debug(r)
                            with Control(d, 2) as c:
                                c.ask(f"RESET {n}")

                    run_window(d, slots, a.seconds, ids, work=work, selected=n)
                    for j in peers:
                        compare(before[j], snapshot(j))
        finally:
            with Control(d, 2) as c:
                for n in slots:
                    c.ask(f"UART {n} OFF")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--serial", required=True)
    p.add_argument("--port", required=True)
    p.add_argument("--wired-and-assigned", action="store_true", required=True)
    p.add_argument("--slots", type=int, choices=(1, 3), default=1)
    p.add_argument("--seconds", type=int, default=60)
    a = p.parse_args()
    check(a.seconds >= 10, "Use at least 10 seconds")
    exercise(a)
