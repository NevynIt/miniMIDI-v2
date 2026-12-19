"""One local, attended R30 step. No sweep, gain beyond ceiling or live monitor."""

from contextlib import ExitStack
from pathlib import Path
import math
import os
import re
import signal
import sys
import time
import wave
import zlib

import rig
from bench import PROBE, BOARDS, bridge
from link import Control, lock, check, fields
from run import identity, status

PRIVATE = Path(".private/r30")
N = 7680
FS = 48000


def stop(*unused):
    # Persistent stop, also checked by the next invocation.
    Path(rig.STOP).touch(mode=0o600, exist_ok=True)
    raise KeyboardInterrupt


def open_window():
    check(not rig.closed(), "STOP")


def mute(ports):
    for p in ports.values():
        try:
            p.write(b"!")
        except Exception:
            pass  # no host heartbeat also mutes each board


def collect(ports, cmd, mode):
    """Send exactly one command per peer. Heartbeats run only in this loop."""
    ready = set()
    lines = {}
    data = {i: bytearray() for i in ports}
    for p in ports.values():
        open_window()
        p.timeout = 0
        p.write_timeout = 0.015
        p.reset_input_buffer()
        p.write((cmd + "\n").encode())
    start = time.monotonic()
    heard = {i: start for i in ports}
    next_ping = 0
    go = None
    sent_mute = False
    while len(lines) < len(ports):
        open_window()
        t = time.monotonic()
        check(t - start < 1.1 and (go or t - start < 0.25), "Local deadline")
        if go and mode == "cut" and t - go >= 0.20 and not sent_mute:
            mute(ports)
            sent_mute = True
        if (
            t >= next_ping
            and not sent_mute
            and not (go and mode == "timeout" and t - go > 0.15)
        ):
            for i, p in ports.items():
                if i not in lines:
                    open_window()
                    p.write(b".")
            next_ping = t + 0.008
        for i, p in ports.items():
            if i in lines:
                continue
            chunk = p.read(p.in_waiting)
            if chunk:
                heard[i] = t
                data[i] += chunk.replace(b"+", b"")
            check(t - heard[i] < (0.07 if i in ready else 0.20), "Reply heartbeat lost")
            while b"\n" in data[i]:
                line, _, data[i] = data[i].partition(b"\n")
                if line == b"READY":
                    check(i not in ready, "Duplicate ready")
                    ready.add(i)
                else:
                    check(line.startswith(b"END "), "Unexpected board reply")
                    lines[i] = line.decode("ascii")
                    if not line.startswith(b"END ok ") and mode not in (
                        "cut",
                        "timeout",
                    ):
                        mute(ports)
                        raise RuntimeError(lines[i])
                    break
        if go is None and len(ready) == len(ports):
            open_window()
            go = time.monotonic()
            ports[min(ports)].write(b"G")  # A raises GP4, or single meter starts
        time.sleep(0.0009)
    return lines


def fetch(ports):
    # Both mics and amplifiers have stopped before either transfer starts.
    active = {i: p for i, p in ports.items() if i != 3}
    blobs = {i: bytearray() for i in active}
    for p in active.values():
        open_window()
        p.write(b"get\n")
    start = time.monotonic()
    length = 13 + N * 4
    while any(len(b) < length for b in blobs.values()):
        open_window()
        check(time.monotonic() - start < 5, "Transfer timed out")
        for i, p in active.items():
            blobs[i] += p.read(p.in_waiting)
        time.sleep(0.002)
    result = {}
    for i, b in blobs.items():
        head, _, pcm = b.partition(b"\n")
        check(
            len(pcm) == 4 * N and head == f"PCM {zlib.crc32(pcm):08x}".encode(),
            "Bad capture checksum or length",
        )
        result[i] = pcm
    return result


def perform(mode, src, db, indices):
    rig.guard()
    d = rig.devices()
    logs = {}
    cmd = (
        "meter"
        if mode.startswith("meter")
        else ("zero" if not db else f"arm {mode} {mode}")
    )
    with lock(PROBE), Control(d, 2) as c, ExitStack() as stack:
        rig.pins(c)
        ports = {}
        for i in indices:
            rig.guard()
            p = stack.enter_context(bridge(d, c, i))
            identity(d, i, p)
            rig.fixture(p, i)
            ports[i] = p
        stats = {i: fields(c.ask(f"DIAG {i}")) for i in ports}
        rig.guard()
        try:
            lines = collect(ports, cmd, mode)
            for i in ports:
                print(lines[i])
                parts = lines[i].split()
                check(parts[2:5] == [BOARDS[i][0], src, str(db)], "Wrong response")
                if mode in ("cut", "timeout"):
                    check(
                        parts[1] in ("timeout", "peer")
                        and int(fields(lines[i])["frames"]) < 15000,
                        "Mute failed",
                    )
                else:
                    check(parts[1] == "ok", "Board stopped")
                    a = fields(lines[i])
                    expected = 0 if not db else (1200 if mode.endswith("S") else 1000)
                    check(int(a["hz"]) == expected, "Wrong tone frequency")
                    check(
                        int(a["frames"]) == 20160
                        and not any(int(a[k]) for k in ("clip", "lost", "right")),
                        "Incomplete",
                    )
                    logs[i] = a
            pcm = fetch(ports) if db else {}
            open_window()
        finally:
            mute(ports)
        time.sleep(0.04)
        for i, p in ports.items():
            open_window()
            p.reset_input_buffer()
            rig.fixture(p, i)
            diag = fields(c.ask(f"DIAG {i}"))
            print(
                "idle",
                i,
                "cumulative UART errors",
                diag["errors"],
                "overflow",
                diag["overflow"],
            )
            check(
                all(diag[k] == stats[i][k] for k in ("errors", "overflow")),
                "Probe link errors",
            )
    return logs, pcm


def level(v):
    return round(20 * math.log10(max(v, 1e-8) / 8388608), 2)


def windows(a):
    values = [
        tuple(map(int, row.split(","))) for row in a["bins"].rstrip("/").split("/")
    ]
    check(len(values) == 21, "Missing meter windows")
    for key, bins in (("floor", values[6:9]), ("signal", values[9:17])):
        check(
            (max(b[0] for b in bins), sum(b[1] for b in bins))
            == tuple(map(int, a[key].split(","))),
            "Meter mismatch",
        )
    stats = []
    for peak, energy, total in values:
        check(energy * 960 >= total**2 and 960 * peak**2 >= energy, "Invalid meter")
        stats.append(
            (
                level(peak),
                level(math.sqrt(energy / 960)),
                level(math.sqrt(energy * 960 - total**2) / 960),
            )
        )
    return stats


def main(args):
    os.umask(0o077)
    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    rig.guard()
    check(len(args) >= 1, "One step required")
    mode = args[0]
    db = 0
    if mode in ("meterB", "meterA"):
        src = "M"
        indices = [2 if mode == "meterB" else 1]
    elif mode in ("zero", "cut", "timeout"):
        src = "Z"
        indices = [1, 2, 3]
    else:
        check(
            re.fullmatch(r"[AC](40|44|48|52|56|60|64|68|72)[NS]", mode)
            and args[1:] == ["--attended"],
            "Use one attended A or C step",
        )
        indices = [1, 2, 3]
        src, db = mode[0], int(mode[1:3])
        PRIVATE.mkdir(mode=0o700, parents=True, exist_ok=True)
        check(
            not PRIVATE.is_symlink() and (PRIVATE.stat().st_mode & 0o077) == 0,
            "Expected private directory",
        )
    print(time.asctime(time.gmtime()), "UTC", mode, "R30", rig.version())
    logs, pcm = perform(mode, src, db, indices)
    for i, a in logs.items():
        if i == 3:
            continue
        if not db:
            stats = windows(a)
            for label, column in (("peak", 0), ("rms", 1), ("ac", 2)):
                print(BOARDS[i][0], "20ms", label, *[r[column] for r in stats])
        for key, count in (("floor", 2880), ("signal", 7680), ("post", 2400)):
            peak, energy = map(int, a[key].split(","))
            print(
                BOARDS[i][0],
                key,
                "dBFS rms",
                level(math.sqrt(energy / count)),
                "peak",
                level(peak),
            )
    if pcm:
        from analyze import report

        stamp = time.strftime("%H%M%S", time.gmtime())
        for i, b in pcm.items():
            open_window()
            r = BOARDS[i][0]
            print("mic", r, stamp, "CRC OK")
            report(b, logs[i])
            with (PRIVATE / f"{stamp}-{mode}-{r}.wav").open("xb") as f, wave.open(
                f, "wb"
            ) as w:
                w.setparams((1, 4, FS, N, "NONE", ""))
                # 24 significant bits stored left aligned in a signed PCM32 WAV.
                import numpy as np

                w.writeframes(
                    (np.frombuffer(b, dtype="<i4") << 8).astype("<i4").tobytes()
                )
    print("END idle")


if __name__ == "__main__":
    main(sys.argv[1:])
