"""Generate offline fixtures using the native TX queues. No silicon model."""

import copy
from pathlib import Path
import struct
import subprocess
import json
import re
from decode import (
    ABC,
    FIRST,
    FRAMES,
    GAPS,
    HZ,
    SIZE,
    TESTS,
    assignment,
    checksum,
    inspect,
    unpack,
)

HERE = Path(__file__).resolve().parent
OUT = HERE.parent / "build/r71"
N = FRAMES * 256
EDGES = [(i * 625 + 32) // 64 for i in range(N + 1)]


def pack(samples):
    # Emulate a left-shifting ISR. Five IN PINS,6 instructions auto-push.
    data = bytearray()
    for i in range(0, len(samples), 5):
        a, b, c, d, e = samples[i : i + 5]
        data.extend(struct.pack("<I", a << 24 | b << 18 | c << 12 | d << 6 | e))
    return bytes(data)


def queues(cmd):
    raw = subprocess.check_output([OUT / "plan", cmd])
    w, x, y, mode = assignment(cmd)
    fmt = struct.Struct("<197I")
    assert len(raw) == fmt.size * 3
    oe = {b: [0] * N for b in (x, y)}
    for b in (w, x, y):
        k = ABC.index(b)
        idx, length, compare, skip, clock, *words = fmt.unpack_from(raw, k * fmt.size)
        assert idx == k and clock == (b == "A")
        if b == w:
            assert not any(words) and not length and not compare and not skip
            continue
        assert bool(skip) == (b == y and mode in ("missed", "exact", "interval"))
        assert bool(compare) == (b == y and mode not in GAPS and mode != "missed")
        for f in range(skip, FRAMES):
            start = (f - skip) * (15 if compare else 16)
            if compare:
                got = sum((oe[x][f * 256 + j] >> 1) << (31 - j) for j in range(32))
                if words[start] != got or start >= length:
                    break
                assert words[start + 1] == 207
                start += 2
            for j in range(208 if compare else 256):
                p = start + j // 16
                if p >= length:
                    break
                oe[b][f * 256 + j + (40 if compare else 0)] = (
                    words[p] >> (30 - 2 * (j % 16))
                ) & 3
    return oe


def generate(cmd):
    watch, x, y, mode = assignment(cmd)
    # Decode X first even when Y has a lower physical GPIO number.
    q = queues(cmd)
    stop = mode in ("high", "low")
    bits = 128 if stop else N
    samples = bytearray(32000)
    local = {b: bytearray(SIZE) for b in (x, y)}
    for j in range(bits):
        lo, hi = EDGES[j : j + 2]
        for t in range(lo, hi):
            samples[t] = (32 if not j % 256 else 0) | (16 if t >= (lo + hi) // 2 else 0)
    for t in range(EDGES[bits], len(samples)):
        samples[t] = (
            32 if not stop else (16 if mode == "high" and t >= EDGES[bits] + 5 else 0)
        )
    for b in (x, y):
        mask = 1 << ABC.index(b)
        for t in range(SIZE):
            tick = min(2 * t, len(samples) - 1)
            local[b][t] = (samples[tick] >> 2) & 12
        for j in range(bits + int(stop)):
            a, z = EDGES[j : j + 2]
            code = q[b][j]
            if code & 1:
                for t in range(a + 2, a + 7):
                    if t % 2 == 0:
                        local[b][t // 2] |= 16 * mask
            # Deliberately simple electrical assumption for test vectors:
            # level changes two ticks after each fall and remains until
            # the next bit. A disabled net returns to the selected bias.
            value = code >> 1 if code & 1 else int(mode == "invert")
            if value:
                for t in range(a + 2, z + 2):
                    samples[t] |= mask
    raw = {b: bytes(v) for b, v in local.items()}
    raw[watch] = pack(samples)
    meta = dict(
        source="synthetic",
        command=cmd,
        boards={
            b: dict(
                size=SIZE,
                pos=SIZE,
                left=0,
                dma=0,
                stall=0,
                finish=1,
                oe=0,
                audio=0,
                hz=HZ,
                clock=3 if b == "A" else 0,
                parked=int(b != watch),
                hash=checksum(raw[b]),
            )
            for b in ABC
        },
    )
    return meta, raw


def adjusted(meta, raw, change):
    m = copy.deepcopy(meta)
    d = raw.copy()
    w = m["command"][2]
    s = unpack(d[w])
    change(s)
    d[w] = pack(s)
    m["boards"][w]["hash"] = checksum(d[w])
    return m, d


def force(meta, raw, ticks):
    # Keep rising Y edges fixed. Move the trailing X edge by a known
    # number of observer samples. Local output enables remain unchanged.
    w, x, y, mode = assignment(meta["command"])
    assert mode == "g0"

    def change(s):
        for j in range(128, N, 256):
            center = EDGES[j] + 2
            for t in range(center - 18, center + 22):
                mask = 1 << ABC.index(x)
                s[t] = (s[t] & ~mask) | (mask if t < center - ticks else 0)

    return adjusted(meta, raw, change)


def save(folder, meta, raw):
    folder.mkdir(exist_ok=True, parents=True)
    (folder / "manifest.json").write_text(json.dumps(meta, indent=2) + "\n")
    for b, buf in raw.items():
        (folder / b).write_bytes(buf)


def check():
    for board in ("pico", "pico2"):
        h = (OUT / board / "scope.pio.h").read_text()
        assert re.findall("0x[0-9a-f]{4},", h) == ["0x2009,", "0x2089,", "0x4006,"]
        assert "scope_wrap_target 2" in h and "scope_wrap 2" in h
    assert pack([1, 2, 3, 4, 5]) == struct.pack("<I", 0x01083105)
    assert unpack(pack(bytearray(range(64)) * 500)) == bytearray(range(64)) * 500
    for cmd in ("71AA01exact", "71AZ01g0", "71CA00g0", "71BB01g0", "71BA01oops", "bad"):
        assert subprocess.run([OUT / "plan", cmd], capture_output=True).returncode == 2
    checks = []
    for observer in "CBA":
        for first in ABC.replace(observer, ""):
            for idx, mode in enumerate(TESTS, 1):
                cmd = f"71{observer}{first}{idx:02d}{mode}"
                meta, raw = generate(cmd)
                q = inspect(meta, raw)
                assert "reason" not in q, (cmd, q)
                assert (
                    q["local_multi"]
                    == q["local_wrong"]
                    == (32 if mode in ("missed", "interval") else 0)
                ), (cmd, q)
                if mode in ("low", "high"):
                    assert q["status"] == "clock stop"
                else:
                    assert q["relative_hz"] == HZ
                    if mode in ("missed", "interval", "exact", "aligned"):
                        x, y = q["pair"]
                        hit = q["bit133"]
                        assert hit["oe"] == (
                            x + y if mode in ("missed", "interval") else x
                        )
                        assert hit["pins"][x] == 0 and hit["pins"][y] == int(
                            y in hit["oe"]
                        )
                    if mode in GAPS:
                        assert len(q["edges"]) == 23
                        assert [a["count"] for a in q["directions"].values()] == [
                            12,
                            11,
                        ]
                        assert all(
                            (a["min_ns"] is None) == (mode == "g0")
                            for a in q["directions"].values()
                        )
                        for z in q["edges"]:
                            j = (z["frame"] - FIRST) * 256 + z["bit"]
                            assert z.get("ticks") == EDGES[j] - EDGES[j - GAPS[mode]], (
                                cmd,
                                z,
                            )
                            assert z["kind"] == (
                                "gap" if mode != "g0" else "unresolved"
                            )
                    else:
                        assert q["local_absent"] == dict(
                            exact=384,
                            interval=352,
                            missed=64,
                            lost=640,
                            novote=640,
                            missing=672,
                            repeat=640,
                            invalid=640,
                            starve=296,
                        ).get(mode, 0), (cmd, q)
                checks.append({k: v for k, v in q.items() if k != "edges"})
    return checks
