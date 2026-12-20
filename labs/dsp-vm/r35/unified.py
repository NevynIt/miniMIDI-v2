"""Call only the Studio desk functions in the linked Arm ELF. No board boot."""

import csv
import hashlib
import struct
from pathlib import Path

from emulate import ARENA, BAD_REQUEST, Board
from pack import BASE, OUT, digest, produce, read_elf
from unicorn import (
    UC_ARCH_ARM,
    UC_MODE_MCLASS,
    UC_MODE_THUMB,
    UC_PROT_EXEC,
    UC_PROT_READ,
    Uc,
)
from unicorn import arm_const as arm

imports = (OUT / "imports.S").read_text().split(".word ")[1:]
sd = 0x30000000  # synthetic, read-only and non-executable
dest = 0x20060000


class Studio(Board):
    stack = 0x2007FFF0

    def __init__(self, fixture):
        sections, symbols = read_elf(fixture)
        self.symbols = symbols
        self.cpu = c = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        c.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M33)
        c.mem_map(ARENA, 0x82000)
        c.mem_map(BASE, 0x200000, UC_PROT_READ | UC_PROT_EXEC)
        for key in ("text", "rodata", "data"):
            c.mem_write(*sections[key])
        targets = struct.unpack(
            f"<{len(imports)}I", c.mem_read(symbols["exports35"], len(imports) * 4)
        )
        assert len(targets) == 21 and all(
            (v & 1) and (BASE < v < BASE + 0x200000 or ARENA < v < ARENA + 0x82000)
            for v in targets
        )
        card = produce(dict(zip([n.strip() for n in imports], targets)))
        c.mem_map(sd, 0x20000, UC_PROT_READ)
        c.mem_write(sd, card)
        self.call("install", sd, sd + 65536, digest(card[65536:]))
        self.call("setup", 255, 0)  # all eight, including the exact-fit 16-page case

    def render(self, mode):
        output = bytearray()
        for k in range(160):
            if k in (0, 12, 65, 112):
                selected = mode if mode != 8 else (4 if k in (12, 112) else 0)
                self.call("setup", 1 << selected, selected)
            if k == 28:
                self.call("setup", 1, 5, expect=BAD_REQUEST)
            event = 0
            if k < 6:
                event = (9 << 16) | ((60 + 3 * k) << 8) | 96
            if k == 27:
                event = (11 << 16) | (74 << 8) | 46
            if 88 <= k < 94:
                event = (8 << 16) | ((60 + 3 * (k - 88)) << 8)
            self.call(
                "desk",
                event,
                dest,
                expect=min(2048, (k + 1) * 1024)
                if k < 88
                else max(0, 2048 - (k - 87) * 32),
            )
            output.extend(self.cpu.mem_read(dest, 128))
        self.call("setup", 0, 0)
        self.call("ready", expect=0)
        return output


if __name__ == "__main__":
    ref = (OUT / "desk.bin").read_bytes()
    assert len(ref) == 160 * 128 and any(ref) and not any(ref[-128:])
    for pages in (16, 24, 64):
        for m in (0, 4, 8):
            result = Studio(OUT / f"pool{pages}.elf").render(m)
            if result != ref:
                raise AssertionError(
                    (
                        pages,
                        m,
                        next(i for i, (a, b) in enumerate(zip(result, ref)) if a != b),
                    )
                )
    rows = []
    for name in (
        "build-r17/native",
        "build-r35/pool16",
        "build-r35/pool24",
        "build-r35/pool64",
    ):
        sym = {
            line.split()[-1]: int(line[:8], 16)
            for line in Path(name + "-pico2.nm").read_text().splitlines()
            if len(line.split()) == 3
        }
        assert sym["__HeapLimit"] == 0x2007D000 and sym["__StackBottom"] == 0x2007E000
        rows.append(
            [
                name,
                sym["__flash_binary_end"] - BASE,
                sym["__end__"] - ARENA,
                sym["__HeapLimit"] - sym["__end__"],
                4096,
                hex(sym.get("_ZN3r355arenaE", 0)),
            ]
        )
    with (OUT / "results/unified.csv").open("w") as f:
        csv.writer(f, lineterminator="\n").writerows(
            [
                [
                    "link",
                    "flashBytes",
                    "staticBytesInclPool",
                    "heapSpanBytes",
                    "extraSlots",
                    "arena",
                ],
                *rows,
            ]
        )
    print(
        "Unified desk native, VM and switches match 5120 int32 sums each",
        hashlib.sha256(ref).hexdigest(),
    )
    print(rows)
