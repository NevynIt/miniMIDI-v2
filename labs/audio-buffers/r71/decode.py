"""Decode one rotating observer and two independent direction witnesses.
No device access. The pin measurement never certifies electrical release.
"""

import json
from pathlib import Path
import struct
import sys

ABC = "ABC"
HZ = 120_000_000
FIRST = 32766
FRAMES = 12
SIZE = 25600
GAPS = {"g0": 0, "g8": 8, "g16": 16, "g32": 32, "invert": 32, "toggle": 32}
TESTS = "missed aligned exact interval lost novote invalid missing repeat starve high low".split() + list(
    GAPS
)
TICK = 1e9 / HZ


class BadCapture(ValueError):
    pass


def check(ok, reason):
    if not ok:
        raise BadCapture(reason)


def assignment(cmd):
    check(
        len(cmd) < 24
        and len(cmd) >= 7
        and cmd[:2] == "71"
        and cmd[4:6].isdecimal()
        and int(cmd[4:6]) > 0,
        "shot ID",
    )
    w, x = cmd[2:4]
    check(w in ABC and x in ABC and w != x and cmd[6:] in TESTS, "assignment")
    return w, x, next(b for b in ABC if b not in (w, x)), cmd[6:]


def checksum(data):
    h = 2166136261
    for v in data:
        h = ((h ^ v) * 16777619) & 0xFFFFFFFF
    return h


def valid_record(b, watch, meta, raw):
    check(
        meta["size"] == meta["pos"] == len(raw) == SIZE and not meta["left"],
        b + " incomplete DMA",
    )
    check(not meta["dma"] and not meta["stall"], b + " DMA error or FIFO stall")
    check(meta["finish"] == 1 and meta["hz"] == HZ, b + " stop or clock setting")
    check(
        meta["clock"] == (3 if b == "A" else 0)
        and not meta["oe"]
        and not meta["audio"],
        b + " output state",
    )
    check(meta["parked"] == int(b != watch), b + " park state")
    check(checksum(raw) == meta["hash"], b + " SRAM digest")


def unpack(raw):
    check(len(raw) == SIZE, "truncated words")
    s = bytearray()
    for (word,) in struct.iter_unpack("<I", raw):
        check(word >> 30 == 0, "nonzero PIO padding")
        s.extend((word >> shift) & 63 for shift in (24, 18, 12, 6, 0))
    return s


def edges(s, mask, rising):
    return [
        i
        for i in range(1, len(s))
        if bool(s[i] & mask) == rising and bool(s[i - 1] & mask) != rising
    ]


def clock(s, mode, physical=False):
    check(s[0] & 48 == 32, "missing trigger")
    low = [0] + edges(s, 16, False)
    high = edges(s, 16, True)
    marks = [0] + edges(s, 32, True)
    stop = mode in ("high", "low")
    bits = 128 if stop else FRAMES * 256
    check(
        len(low) == bits + 1 and len(high) == bits + int(mode == "high"), "BCLK count"
    )
    check(len(marks) == (1 if stop else FRAMES + 1), "FS count")
    check(all(abs(x - y) <= 1 for x, y in zip(marks, low[::256])), "FS phase")
    # A starts with a stretched first low. Neither this trigger nor the
    # ending FS plateau is a complete period. A physical input synchronizer
    # can also shift one edge of a nine-tick period by a tick.
    shortest = 8 if physical else 9
    check(all(shortest <= y - x <= 11 for x, y in zip(low[1:], low[2:])), "BCLK period")
    check(
        all(
            3 <= h - x <= (11 if physical and not x else 6) and 3 <= y - h <= 6
            for x, h, y in zip(low, high, low[1:])
        ),
        "BCLK width",
    )
    ends = edges(s, 32, False)
    check(
        len(ends) == (1 if stop else FRAMES)
        and all(
            7 <= y - x <= (17 if physical and not x else 12)
            for x, y in zip(marks, ends)
        ),
        "FS width",
    )
    check(
        all(
            (b & 48) == (16 if mode == "high" else 0 if stop else 32) for b in s[-512:]
        ),
        "clock tail",
    )
    rate = None
    if not stop:
        check(
            all(2498 <= y - x <= 2502 for x, y in zip(marks[1:], marks[2:])),
            "FS spacing",
        )
        # Estimate against the programmed 48 kHz reference. Skip the trigger.
        rate = (marks[-1] - marks[1]) * 48000 / (FRAMES - 1)
        check(
            all(
                abs((a - low[256]) - (i - 256) * rate / 12288000) < 2.25
                for i, a in enumerate(low)
                if i
            ),
            "sample timing residual",
        )
    return low, rate


def local(buf, b, n=FRAMES, stop=False, halt_at=128):
    """As in R38/R67, only index the local OE by local synchronized clocks."""
    mask = 16 << ABC.index(b)
    check(not any(v & ~(mask | 12) for v in buf), b + " unexpected direction")
    low = edges(buf, 4, False)
    marks = edges(buf, 8, True)
    check(
        len(low) == (halt_at if stop else n * 256) and len(marks) == (0 if stop else n),
        b + " local marker count",
    )
    check(
        all(abs(x - y) <= 1 for x, y in zip(marks, low[255::256])),
        b + " local FS phase",
    )
    check(all(2 <= y - x <= 7 for x, y in zip(low, low[1:])), b + " local bit bins")
    hits = [False] + [any(v & mask for v in buf[x:y]) for x, y in zip(low, low[1:])]
    if stop:
        hits.append(any(v & mask for v in buf[low[-1] : low[-1] + 6]))
    return hits


def presence(witnesses, start=1):
    """Separate clocks give same-bit co-enables only, never a signed time."""
    lengths = set(map(len, witnesses.values()))
    check(len(lengths) == 1, "unequal witness lengths")
    active = [
        "".join(b for b, oe in witnesses.items() if oe[i]) for i in range(lengths.pop())
    ]
    return active, sum(len(v) > 1 for v in active[start:])


def edge_pair(before, after, old_center, new_center):
    # Both binary series use the same observer. Select the trailing edge
    # after the final sentinel and the leading edge before the next center.
    a, b = old_center, new_center
    check(
        96 <= a <= b < len(before) - 96 and len(before) == len(after),
        "clipped edge window",
    )
    check(all(before[a - 1 : a + 2]) and all(after[b - 1 : b + 2]), "sentinel absent")
    off = before.find(b"\x00", a)
    on = after.rfind(b"\x00", 0, b) + 1
    check(a < off < b + 85 and a - 85 < on <= b, "no isolated transition")
    check(
        not any(before[off : b + 96]) and not any(after[a - 96 : on]),
        "extra transition",
    )
    dt = on - off
    # One sample of uncertainty for each endpoint, rounded outwards.
    label = "gap" if dt > 2 else "overlap" if dt < -2 else "unresolved"
    return dict(
        kind=label,
        ticks=dt,
        ns=round(dt * TICK, 3),
        bounds_ns=[round((dt - 2) * TICK, 3), round((dt + 2) * TICK, 3)],
        off=off,
        on=on,
    )


def signed_edges(s, low, x, y, mode, physical=False):
    levels = {
        b: bytes(int(bool(v & (1 << ABC.index(b))) != (mode == "invert")) for v in s)
        for b in (x, y)
    }
    gap = GAPS[mode]
    result = []
    for j in range(128, FRAMES * 256, 128):
        old, new = (x, y) if j % 256 else (y, x)
        # A physical sender can reach the observer six or seven ticks after
        # BCLK. Check inside the first sentinel, then search back to the
        # measured transition. No phase correction is added to either edge.
        a = low[j - gap - 1] + 6
        b = low[j] + (9 if physical else 6)
        row = dict(direction=old + new, frame=FIRST + j // 256, bit=j % 256)
        try:
            row.update(edge_pair(levels[old], levels[new], a, b))
        except BadCapture as e:
            row.update(kind="unresolved", reason=str(e))
        result.append(row)
    return result


def owner(j, x, y, mode):
    if mode in GAPS:
        if j % 128 >= 128 - GAPS[mode]:
            return ""
        return x if j % 256 < 128 else y
    w = (j % 256) // 32
    if w == 0:
        return "" if mode == "interval" and (j // 256 + 1) % 4 else x
    if w in (2, 4):
        return x if (j >= 512) == (w == 4) else y
    return ""


def decode(meta, raw):
    w, x, y, mode = assignment(meta["command"])
    source = meta["source"]
    check(source in ("synthetic", "R72 pins"), "capture provenance")
    for b in ABC:
        valid_record(b, w, meta["boards"][b], raw[b])
    s = unpack(raw[w])
    physical = source == "R72 pins"
    low, rate = clock(s, mode, physical)
    stopped = mode in ("low", "high")
    oe = {b: local(raw[b], b, stop=stopped) for b in (x, y)}
    for b in (x, y):
        check(
            not any(z & (16 << ABC.index(b)) for z in raw[b][-1024:]),
            b + " active tail",
        )
    active, multi = presence(oe)
    scored = range(1, len(active))
    wrong = sum(any(k != owner(i, x, y, mode) for k in active[i]) for i in scored)
    absent = sum(
        bool(owner(i, x, y, mode)) and owner(i, x, y, mode) not in active[i]
        for i in scored
    )
    rows = signed_edges(s, low, x, y, mode, physical) if mode in GAPS else []
    report = dict(
        source=source,
        cmd=meta["command"],
        observer=w,
        pair=x + y,
        clock="A",
        mode=mode,
        samples=len(s),
        relative_hz=rate,
        missing_samples="none detected",
        local_multi=multi,
        local_wrong=wrong,
        local_absent=absent,
        edges=rows,
        release="unproven",
    )
    if rows:
        report["directions"] = {}
        for pair in (x + y, y + x):
            events = [r for r in rows if r["direction"] == pair]
            uncertain = sum(r["kind"] == "unresolved" for r in events)
            # Do not publish a reassuring minimum from an incomplete subset.
            report["directions"][pair] = dict(
                count=len(events),
                unresolved=uncertain,
                min_ns=None if uncertain else min(r["ns"] for r in events),
                min_lower_ns=(
                    None if uncertain else min(r["bounds_ns"][0] for r in events)
                ),
            )
    if not stopped:
        mark = 2 * 256 + 133
        t = low[mark] + (9 if physical else 6)
        report.update(
            bit133=dict(
                oe=active[mark],
                pins={b: (s[t] >> ABC.index(b)) & 1 for b in (x, y)},
                sample=t,
            )
        )
    unclear = any(row["kind"] == "unresolved" for row in rows)
    # A bad data edge and a timing ambiguity are independently reportable.
    report["status"] = (
        "inconclusive" if unclear else "clock stop" if stopped else "decoded"
    )
    report["level_overlap"] = sum(r["kind"] == "overlap" for r in rows)
    return report


def inspect(meta, raw):
    try:
        return decode(meta, raw)
    except (BadCapture, KeyError, TypeError, IndexError, struct.error) as error:
        return dict(status="inconclusive", reason=str(error), release="unproven")


def read(path):
    try:
        meta = json.loads((path / "manifest.json").read_text())
        return inspect(meta, {b: (path / b).read_bytes() for b in ABC})
    except (OSError, ValueError) as error:
        return dict(status="inconclusive", reason=str(error), release="unproven")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("usage: python3 r71/decode.py CAPTURE_DIRECTORY")
    result = read(Path(sys.argv[1]))
    print(json.dumps(result, indent=2))
    sys.exit(2 if result["status"] == "inconclusive" else 0)
