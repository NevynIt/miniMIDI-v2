"""Convert link-time addresses into a build-local, immutable import directory."""

import csv
import re
import struct
import subprocess
from pathlib import Path

OUT = Path("build-r35")
ELF = OUT / "study.elf"
BASE = 0x10000000
NAMES = [
    "lookup",
    "gain",
    "two",
    "one",
    "five",
    "parallel",
    "programs",
    "sine",
    "interpreter",
]
# Explicit per-component contract. The builder checks it against emitted code.
NEEDS = {
    "two": ["lookup", "gain"],
    "one": ["lookup", "gain"],
    "five": ["lookup", "gain"],
    "parallel": ["lookup", "gain"],
    "interpreter": ["gain", "sine"],
}
FM = dict(zip(NAMES[2:6], (2, 1, 5, 32)))


def read_elf(elf=ELF):
    def read(*args):
        return subprocess.check_output(
            ["arm-none-eabi-" + args[0], *args[1:], elf], text=True
        )

    symbols = {}
    for line in read("nm", "-n").splitlines():
        if m := re.match(r"^(\w{8}) \w (\S+)$", line):
            symbols[m[2]] = int(m[1], 16)
    sec = {}
    data = elf.read_bytes()
    for line in read("objdump", "-h").splitlines():
        if m := re.match(r"^\s*\d+ \.(\w+)\s+(\w+)\s+(\w+)\s+\w+\s+(\w+)", line):
            size, addr, offset = [int(x, 16) for x in m.groups()[1:]]
            sec[m[1]] = (addr, data[offset : offset + size])
    return sec, symbols


def digest(data):
    h = 2166136261
    for byte in data:
        h = ((h ^ byte) * 16777619) & 0xFFFFFFFF
    return h


def produce(exports=None):
    sec, sym = read_elf()
    entries = {k: [] for k in NAMES}
    current = None
    for line in (OUT / "links.txt").read_text().splitlines():
        if m := re.match(r"RELOCATION RECORDS FOR \[\.(\w+)\]", line):
            current = m[1]
        if current in entries and (m := re.match(r"^(\w{8})\s+(\S+)\s+(.*)", line)):
            if m[2] != "R_ARM_ABS32":
                raise ValueError(f"{current} unsupported {line}")
            entries[current].append((int(m[1], 16), m[3]))
    desc = bytearray()
    card = bytearray(65536)
    fixes = []
    report = []
    for name in NAMES:
        origin, data = sec[name]
        off = origin - BASE
        assert 0 <= off <= 65536 - len(data) and data and not off % 4
        data = bytearray(data)
        first = len(fixes)
        imports = []
        deps = set()
        for pos, symbol in entries[name]:
            value = struct.unpack_from("<I", data, pos)[0]
            if sec["host"][0] <= value < sec["host"][0] + len(sec["host"][1]):
                imports.append(symbol)
                if exports is not None:
                    struct.pack_into("<I", data, pos, exports[symbol])
                continue
            target = next(
                n for n in NAMES if sec[n][0] <= value < sec[n][0] + len(sec[n][1])
            )
            if target != name:
                deps.add(target)
            fixes.append((pos, NAMES.index(target), value - sec[target][0]))
        card[off : off + len(data)] = data
        assert deps == set(NEEDS.get(name, [])), (name, deps)
        entry = step = patch = 0
        if name in FM:
            alg = FM[name]
            entry = sym[f"block{alg}"] - origin + 1
            step = sym[f"fm{alg}"] - origin + 1
            patch = sym[f"patch_fm{alg}"] - sec["programs"][0]
            assert 0 < step < len(data) and 0 <= patch <= len(sec["programs"][1]) - 12
        if name == "interpreter":
            entry = sym["interpret"] - origin + 1
        assert 0 <= entry < len(data)
        num = len(fixes) - first
        desc += struct.pack(
            "<I8H",
            digest(data),
            off,
            len(data),
            sum(1 << NAMES.index(n) for n in deps),
            first,
            num,
            entry,
            step,
            patch,
        )
        report.append(
            [
                name,
                len(data),
                (len(data) + 1023) // 1024,
                "+".join(sorted(deps)),
                num,
                len(imports),
                " ".join(sorted(set(imports))),
            ]
        )
    assert len(fixes) <= 96
    directory = (
        struct.pack("<II", 0x350001, len(fixes))
        + desc
        + b"".join(struct.pack("<HHH", *f) for f in fixes)
    )
    if exports is not None:
        return bytes(card + directory)
    (OUT / "pages.sd").write_bytes(card + directory)
    last = max(sec[n][0] + len(sec[n][1]) - BASE for n in NAMES)
    (OUT / "results/demo.hex").write_text(
        card[:last].hex() + "\n" + directory.hex() + "\n"
    )
    with (OUT / "results/parts.csv").open("w") as f:
        csv.writer(f, lineterminator="\n").writerows(
            [
                [
                    "part",
                    "bytes",
                    "pages",
                    "dependencies",
                    "moving",
                    "fixed",
                    "imports",
                ],
                *report,
            ]
        )
    print(
        f"{len(directory)} B directory, {len(fixes)} fixups, {sum(row[5] for row in report)} resident references"
    )


if __name__ == "__main__":
    produce()
