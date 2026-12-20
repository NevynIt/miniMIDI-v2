"""Repeat the exact R35 transitions on the linked M33 image."""

import csv
import hashlib
import json
import re
import struct

from emulate import (
    ARENA,
    BAD_IMAGE,
    BAD_REQUEST,
    BUSY,
    CARD,
    FRAGMENTED,
    FULL,
    MISSING,
    OUT,
    SEC,
    Board,
)
from pack import NAMES, digest
from unicorn import UC_HOOK_CODE

results = OUT / "results"
phrases = (OUT / "phrases.bin").read_bytes()
assert len(phrases) == 4 * 160 * 216
assert len(CARD) == 65536 + 368
slots = [struct.unpack_from("<I8H", CARD, 65544 + i * 20) for i in range(9)]
assert sum(p[2] for p in slots[:6]) == 2908
assert slots[8][2] > 9 * 1024 and slots[8][2] <= 10 * 1024
algos = [2, 1, 5, 32]
checks = []
steps = []
counts = []


def record(test, outcome):
    checks.append([test, outcome])


def phrase(i, first=0, n=160):
    start = ((i % 4) * 160 + first) * 216
    return phrases[start : start + n * 216]


def unchanged(b, op, *args, expect):
    def snap():
        return (
            b.data("pool", b.info(0)),
            b.data("phrase", 88),
            bytes(b.cpu.mem_read(ARENA, 65536)),
        )

    before = snap()
    b.call(op, *args, expect=expect)
    assert before == snap(), (op, args, expect)


def verify(b, kit):
    """Check all pages, every byte of relocated parts, and no stale code references."""
    runs = b.runs()
    owners = [-1] * 64
    for i, (start, n) in enumerate(runs):
        assert start + n <= 64
        for p in range(start, start + n):
            assert owners[p] == -1
            owners[p] = i
        if n and i >= 9:
            assert (
                b.cpu.mem_read(ARENA + start * 1024, n * 1024) == bytes([i]) * 1024 * n
            )
    roots = b.info(2)
    need = set()
    for i in range(8):
        if roots & (1 << i):
            need.update([0, 1, 2 + i % 4])
            if i >= 4:
                need.update([6, 7, 8])
    if kit and roots:
        need.update(range(6))
    assert b.info(3) == sum(1 << i for i in need)

    def address(i):
        if kit and i < 6:
            return ARENA + runs[0][0] * 1024 + slots[i][1]
        return ARENA + runs[i][0] * 1024

    for i, (checksum, off, size, deps, first, num, *_) in enumerate(slots):
        n = (size + 1023) // 1024 if i in need else 0
        if kit and i < 6:
            n = 3 if not i and roots else 0
        assert runs[i][1] == n, (i, runs[i], n)
        if i not in need:
            continue
        image = bytearray(CARD[off : off + size])
        assert checksum == digest(image)
        # Reconstruct targets independently from the original absolute words.
        for j in range(first, first + num):
            pos = struct.unpack_from("<H", CARD, 65536 + 188 + 6 * j)[0]
            value = struct.unpack_from("<I", image, pos)[0]
            t = next(
                t
                for t in need
                if SEC[NAMES[t]][0] <= value < SEC[NAMES[t]][0] + slots[t][2]
            )
            struct.pack_into("<I", image, pos, address(t) + value - SEC[NAMES[t]][0])
        assert b.cpu.mem_read(address(i), size) == image
    for i in range(8):
        fn, ins, op = struct.unpack_from("<III", b.data("pool", 224), 128 + i * 12)
        if not (1 << i) & roots:
            assert not (fn or ins or op)
            continue
        part = 2 + i % 4
        image = 8 if i >= 4 else part
        assert fn == address(image) + slots[image][6] and fn & 1
        if i >= 4:
            assert ins == address(6) + slots[part][8]
            assert op == address(part) + slots[part][7] and op & 1
        else:
            assert not (ins or op)
    return owners


def snapshot(b, stage):
    owners = verify(b, True)
    spans = "".join(
        "."
        if i == -1
        else "F"
        if i == 0
        else "P"
        if i == 6
        else "S"
        if i == 7
        else "V"
        if i == 8
        else "D"
        for i in owners
    )
    steps.append(
        {
            "stage": stage,
            "pages": spans,
            "free": spans.count("."),
            "longest": max(map(len, re.findall(r"\.+", spans)), default=0),
            "roots": b.info(2),
            "moved": b.info(4) if stage in ("packed", "shifted") else 0,
        }
    )


def fragment():
    b = Board(True)
    b.call("reserve", 9, 3)
    b.call("change", 15)
    for i in range(10, 20):
        b.call("reserve", i, 6 if i < 19 else 4)
    snapshot(b, "full")
    unchanged(b, "change", 31, expect=FULL)
    for i in range(9, 20, 2):
        b.call("reserve", i, 0)
    snapshot(b, "holes")
    assert (steps[-1]["free"], steps[-1]["longest"]) == (31, 6)
    assert b.play(1, 0, 17) == phrase(1, 0, 17)
    assert any(b.data("phrase", 88)[76:84])
    unchanged(b, "change", 31, expect=FRAGMENTED)
    unchanged(b, "reserve", 20, 10, expect=FRAGMENTED)
    b.call("park", 1)
    for op, args in [("compact", ()), ("change", (0,)), ("reserve", (10, 0))]:
        unchanged(b, op, *args, expect=BUSY)
    b.call("park", 0)
    b.call("compact")
    snapshot(b, "packed")
    assert steps[-1]["moved"] == 33 and steps[-1]["longest"] == 31
    b.call("change", 31)
    snapshot(b, "vm")
    b.call("change", 255)
    snapshot(b, "share")
    assert steps[-1]["pages"] == steps[-2]["pages"]
    assert b.play(5, 17, 26) == phrase(5, 17, 26)
    b.call("reserve", 10, 0)
    b.call("compact")
    snapshot(b, "shifted")
    assert steps[-1]["moved"] == 37 and b.info(5) == 30
    assert b.play(5, 43, 69) == phrase(5, 43, 69)
    b.call("change", 15)
    snapshot(b, "release")
    assert b.play(1, 112, 48) == phrase(1, 112, 48)
    b.call("change", 0)
    snapshot(b, "empty")
    assert steps[-1]["free"] == 40
    record(
        "failure atomicity",
        "full, fragmented, busy x3 and reserve fragmented kept all 65536 bytes, bindings and voice",
    )
    record(
        "FM1 held across two moves",
        "native 17 blocks, VM 95, native 48 including release. 5120 identical samples and 160 identical states",
    )
    record(
        "fragmentation",
        "31 free, largest 6, need 10. Moved 33 KiB, then 37 KiB including overlapping interpreter",
    )
    (results / "layout.json").write_text(json.dumps(steps, indent=2) + "\n")


def migrations():
    for kit in (False, True):
        b = Board(kit)
        b.call("reserve", 9, 2)
        b.call("change", 1)
        b.call("reserve", 10, 4)
        b.call("change", 3)
        b.call("reserve", 11, 3)
        b.call("change", 255)
        verify(b, kit)
        for root in range(8):
            assert b.play(root) == phrase(root)
        for i in range(9, 12):
            b.call("reserve", i, 0)
        b.call("compact")
        verify(b, kit)
        for root in range(8):
            assert b.play(root) == phrase(root)
        for root in range(4):
            b.call("change", 1 << root)
            assert b.play(root, 0, 47) == phrase(root, 0, 47)
            b.call("change", 16 << root)
            assert b.play(root + 4, 47, 50) == phrase(root, 47, 50)
            b.call("change", 1 << root)
            assert b.play(root, 97, 63) == phrase(root, 97, 63)
        for mask in [255, 64, 16, 8, 0, 15, 240, 64, 0]:
            b.call("change", mask)
            verify(b, kit)
        record(
            "bundle" if kit else "independent",
            "8 roots x 160 blocks x 32 frames before and after relocation plus 4 native -> VM -> native migrations. Output, 21 words and envelope exact per block",
        )


def faults():
    data = bytearray(CARD)
    data[-1] ^= 1
    Board(image=bytes(data), expected=BAD_IMAGE)
    for i in range(9):
        data = bytearray(CARD)
        data[slots[i][1]] ^= 1
        b = Board(image=bytes(data))
        if i >= 3:
            b.call("change", 1)
        unchanged(b, "change", 255, expect=BAD_IMAGE)
        if i >= 3:
            assert b.play(0) == phrase(0)
    b = Board()
    b.call("change", 1)
    for i in range(9):
        unchanged(b, "change", 255, 1 << i, expect=MISSING)
    unchanged(b, "change", 256, expect=BAD_REQUEST)
    b.call("reserve", 9, 61)
    verify(b, False)
    unchanged(b, "change", 255, expect=FULL)
    b.call("change", 8)
    verify(b, False)
    assert b.play(3) == phrase(3)
    b.call("park", 1)
    unchanged(b, "perform", 0, 0, 1, expect=BAD_REQUEST)
    b.call("park", 0)
    b.call("reserve", 9, 0)
    b.call("change", 0)
    for i in range(9, 64):
        b.call("reserve", i, 1)
    for i in range(9, 64, 2):
        b.call("reserve", i, 0)
    b.call("compact")
    verify(b, False)
    record(
        "reject",
        "9 missing, 9 corrupted, 1 directory mismatch, invalid root, unbound call, full pool. Exact-fit FM2 -> FM32 replaced in place",
    )
    record(
        "churn",
        "55 one-page occupants, alternate owners removed, 27 intact after compaction",
    )


def reference():
    data = (OUT / "solo.pcm").read_bytes()
    assert len(data) == 211200
    h = 2166136261
    for (sample,) in struct.iter_unpack("<H", data):
        h = ((h ^ sample) * 16777619) & 0xFFFFFFFF
    assert h == 0xF48792B7
    for kit in (False, True):
        b = Board(kit)
        b.call("reserve", 9, 3)
        b.call("change", 255)
        for a, end in [(0, 1100), (1100, 2200), (2200, 3300)]:
            if a == 1100:
                b.call("reserve", 9, 0)
                b.call("compact")
            if a == 2200:
                b.call("change", 1)
            verify(b, kit)
            b.call("park", 1)
            b.call("solo", a, end - a)
            b.call("park", 0)
        assert b.data("audio", len(data)) == data
    record(
        "R16 solo both policies",
        f"30 voices, 105600 samples, FNV16 {h:08x}, SHA256 {hashlib.sha256(data).hexdigest()}",
    )


def instructions():
    b = Board(True)
    b.call("change", 255)
    b.call("park", 1)
    entry, host = 0, 0

    def count(_, address, *args):
        nonlocal entry, host
        if address < ARENA + 65536:
            entry += 1
        else:
            host += 1

    b.cpu.hook_add(UC_HOOK_CODE, count)
    b.cpu.ctl_flush_tb()
    for i in range(8):
        b.call("perform", i, 0, 1)
        entry, host = 0, 0
        b.call("perform", i, 1, 1)
        assert entry > 0 and b.data("capture", 432)[216:] == phrase(i, 1, 1)
        counts.append([algos[i % 4], "VM" if i >= 4 else "native", entry, host])
    record(
        "storage",
        f"{b.info(0)} B pool metadata and bindings, {b.info(1)} B shared VM workspace, {len(CARD) - 65536} B immutable directory",
    )
    with (results / "instructions.csv").open("w") as f:
        csv.writer(f, lineterminator="\n").writerows(
            [["algorithm", "entry", "arenaHooks", "hostHooks"], *counts]
        )


if __name__ == "__main__":
    fragment()
    migrations()
    faults()
    reference()
    instructions()
    with (results / "checks.csv").open("w") as f:
        csv.writer(f, lineterminator="\n").writerows([["case", "result"], *checks])
    for name, value in checks:
        print(name, "·", value)
