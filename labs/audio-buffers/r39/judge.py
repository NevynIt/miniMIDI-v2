"""Decode independent local directions, pad status and wire nibbles."""

import struct

ABC = "ABC"
ORDERS = ["ABC", "BAC", "CAB", "CBA", "BCA", "ACB"]
REC = 32000 + 1536


def need(ok, msg):
    if not ok:
        raise ValueError(msg)


def checksum(data):
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def stamp(x):
    x = ((x ^ (x >> 16)) * 0x7FEB352D) & 0xFFFFFFFF
    x = ((x ^ (x >> 15)) * 0x846CA68B) & 0xFFFFFFFF
    return x ^ (x >> 16)


def voice(n, i, b):
    return (
        0x80000000
        | ((b + 1) << 28)
        | (i << 24)
        | (stamp((n << 12) | (i << 4) | b) & 0xFFFFFF)
    )


def expected(case, phase, assignment=None):
    iso = case.startswith("I")
    t = case[1]
    n = 0 if iso else int(case[2:])
    length = 3 if iso else [1, 3, 1, 3 if t == "W" else 12][phase]
    if assignment is None:
        assignment = 0x39420103 if t == "W" else 0x39C6020C
    row = []
    for i in range(length):
        words = [None] * 8
        if iso:
            words[2 + i * 2] = (
                t,
                int(case[3]) * 0xFFFFFFFF if i == 2 else voice(0, i, ABC.index(t)),
            )
        else:
            tag = 0xD3000000 | (n << 8) | ([0, 1, 4, 5][phase] + i)
            words[0] = (
                "A",
                tag ^ (0x04000000 if phase == 3 and t == "X" and i == 2 else 0),
            )
            if phase == 0:
                words[4] = ("A", assignment)
            if phase == 1 and not (i == 1 and t == "N"):
                words[4] = (ABC[i], stamp(assignment ^ (n << 12) ^ (0xACE10000 + i)))
            if phase == 2 and t != "N":
                words[4] = ("A", stamp(assignment ^ (n << 12) ^ 0x39434D54))
            if phase == 3 and t != "N" and not (t == "X" and i >= 2):
                if t == "W":
                    words[4] = (ABC[i], voice(n, i, i))
                else:
                    for w, b in zip([2, 4, 6], ORDERS[i % 6]):
                        if b == "B" and t in "VLT":
                            continue
                        words[w] = (b, voice(n, i, ABC.index(b)))
        row += words
    if not iso and phase == 3 and t == "C":
        row = row[:4]
    return row


def edges(seq, bit, rise):
    return [
        i
        for i in range(1, len(seq))
        if (seq[i] ^ seq[i - 1]) & bit and bool(seq[i] & bit) == rise
    ]


def local(buf, pin, bits, cut, prefix=False):
    mask = 1 << pin
    need(not any(x & ~(mask | 12) for x in buf), "unassigned direction")
    low = edges(buf, 4, False)
    fs = edges(buf, 8, True)
    if prefix:
        need(len(fs) >= bits // 256 + 2, "short stream recording")
        fs = fs[: bits // 256 + 1]
    need(len(fs) == bits // 256 + 1, f"FS count {fs[:15]} {len(low)}")
    need(low, "no local clocks")
    low = low[min(range(len(low)), key=lambda i: abs(low[i] - fs[0])) :]
    if prefix:
        low = low[: bits + 1]
    need(len(low) == bits + 1, f"BCLK count {len(low)} wanted {bits+1}")
    need(all(abs(x - y) <= 1 for x, y in zip(fs, low[::256])), "FS phase")
    need(all(2 <= j - i <= 8 for i, j in zip(low, low[1:])), "bit bins")
    # A starts its first bit from FS. Its BCLK mirror can trail the FS
    # mirror by one DMA sample. Demand a pulse that also spans the fall.
    if pin == 4 and fs[0] + 1 == low[0] and buf[fs[0]] & mask:
        need(buf[low[0]] & mask, "enable ended before first bit")
        low[0] = fs[0]
    need(
        not any(v & mask for v in buf[: low[0]])
        and (prefix or not any(v & mask for v in buf[low[-1] + (6 if cut else 0) :])),
        "stray output",
    )
    need(len(buf) - low[-1] > 100, "no release margin")
    active = [any(x & mask for x in buf[l:r]) for l, r in zip(low, low[1:])]
    pulses = len(edges(buf[: low[-1]] if prefix else buf, mask, True))
    # With a cut at bit 128 one final short B pulse can occur before park.
    extra = int(cut and any(v & mask for v in buf[low[-1] : low[-1] + 6]))
    need(pulses == sum(active) + extra, "pulse count")
    return active, dict(
        incomplete=extra,
        first=low[0],
        last=low[-1],
        tail=len(buf) - low[-1],
        enabled=sum(active),
        samples=len(buf),
        pulses=pulses,
    )


def pad(buf, name, expected_bits, rates=(2.5, 2.8)):
    need(all((v & 48) in (0, 48) and (v & 3) in (0, 3) for v in buf), "GPIO override")
    runs = []
    for i, v in enumerate(buf):
        if not v & 32:
            continue
        if not runs or i - runs[-1][-1] > 12:
            runs.append([])
        runs[-1].append(i)
    active = [i for i, v in enumerate(expected_bits) if v]
    if not active:
        need(not runs, name + " idle pad")
    else:
        need(len(runs) == 3, f"{name} pad groups {[(a[0],a[-1]) for a in runs]}")
        spans = [a[-1] - a[0] + 1 for a in runs]
        centers = [(a[-1] + a[0]) / 2 for a in runs]
        stride = (centers[-1] - centers[0]) / 640
        slots = [(c / stride - 8 - 16) for c in centers]
        need(
            rates[0] < stride < rates[1]
            and all(abs(a - e) < 5 for a, e in zip(slots, [64, 384, 704])),
            f"pad sample rate {stride}, positions {slots}",
        )
        need(all(abs(l / stride - 32) < 4 for l in spans), f"pad spans {spans}")
        need(len(buf) - runs[-1][-1] > 100, "late pad release")
        need(all(29 <= len(r) <= 56 for r in runs), "pad sample count")

    return dict(
        samples=len(buf),
        groups=[[r[0], r[-1], len(r)] for r in runs],
        pulses=len(edges(buf, 32, True)),
    )


def read(raw, lane):
    words = []
    for w in struct.iter_unpack("<4I", raw):
        v = 0
        for x in w:
            for j in range(7, -1, -1):
                v = (v << 1) | ((x >> (j * 4 + lane)) & 1)
        words.append(v)
    return words


def validate(b, raw, info, bits):
    localbuf = raw[: info["size"]]
    wire = raw[32000 : 32000 + bits // 2]
    need(
        len(raw) == REC
        and checksum(localbuf) == info["hash"]
        and checksum(wire) == info["wire"],
        b + " capture integrity",
    )
    need(
        info["pc"] == info["park"]
        and not (
            info["err"] or info["rem"] or info["dir"] & 0x70 or info["status"] & 0x3000
        )
        and info["ctrl"] == 7
        and info["pad"] == 0x42,
        b + " final registers",
    )
    return localbuf, wire


def phase_result(case, phase, stats, blobs, assignment=None, *, pad_rates=(2.5, 2.8)):
    row = expected(case, phase, assignment)
    bits = len(row) * 32
    ispad = case[0] == "I" and case[2] == "P"
    split = case[0] == "S"
    findings = {}
    masks = []
    for b in ABC:
        raw = blobs[b]
        info = stats[b]
        localbuf, wire = validate(b, raw, info, bits)
        expected_bits = [bool(w and w[0] == b) for w in row for _ in range(32)]
        if ispad:
            f = pad(localbuf, b, expected_bits, pad_rates)
            if b == case[1]:
                lo, hi, _ = f["groups"][-1]
                need(
                    all(
                        (v & 2) == 2 * int(case[3])
                        for v in localbuf[lo : hi + 1]
                        if v & 32
                    ),
                    "last driven pad level",
                )
        else:
            hits, f = local(
                localbuf, 4 + ABC.index(b) if split else 4, bits, bits == 128
            )
            masks.append(hits)
            mismatch = [
                i for i, (x, y) in enumerate(zip(hits, expected_bits)) if x != y
            ]
            need(
                not mismatch,
                f"{b} direction {len(mismatch)} positions {mismatch[:20]} got {f}",
            )
        lanes = [read(wire, k) for k in range(3 if split else 1)]
        for j, w in enumerate(row):
            if w:
                actual = lanes[ABC.index(w[0]) if split else 0][j]
                need(
                    actual == w[1],
                    f"{b} received {actual:08x}, expected {w[1]:08x} from {w[0]} at word {j}",
                )
        f.update(
            checked=sum(w is not None for w in row),
            peers=sum(w is not None and w[0] != b for w in row),
        )
        findings[b] = f
    multi = sum(sum(v) > 1 for v in zip(*masks))
    need(multi == 0, "overlap")
    return dict(
        boards=findings,
        words=[w and (w[0] + f"{w[1]:08x}") for w in row],
        bits=bits,
        overlap=multi,
    )
