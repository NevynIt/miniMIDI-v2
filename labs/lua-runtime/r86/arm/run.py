"""Instruction and allocation evidence from a freestanding Arm link, no peripherals or cycle model."""

import json
import struct
import subprocess as sp
from pathlib import Path

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_MCLASS, UC_MODE_THUMB, Uc
from unicorn.arm_const import (
    UC_ARM_REG_LR,
    UC_ARM_REG_MSP,
    UC_ARM_REG_PC,
    UC_ARM_REG_R0,
    UC_CPU_ARM_CORTEX_M0,
    UC_CPU_ARM_CORTEX_M33,
)


def exercise(cpu, model):
    if Path("/tmp/minimidi-watch-20261219/STOP").exists():
        raise SystemExit("STOP")
    folder = Path("build-r86") / cpu
    elf = folder / "arm-run"
    sym = {}
    for line in sp.check_output(["arm-none-eabi-nm", elf], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            sym[fields[2]] = int(fields[0], 16)
    m = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    m.ctl_set_cpu_model(model)
    rom = 0x10000000
    ram = 0x20000000
    m.mem_map(rom, 2 << 20)
    m.mem_map(ram, 264 << 10)
    for name, base in [("text", rom), ("data", ram)]:
        path = folder / (name + ".bin")
        sp.run(
            ["arm-none-eabi-objcopy", "-j", "." + name, "-O", "binary", elf, path],
            check=True,
        )
        m.mem_write(base, path.read_bytes())
    stop = rom + 0x1FFFF0
    m.reg_write(UC_ARM_REG_MSP, ram + 256 * 1024)
    m.reg_write(UC_ARM_REG_LR, stop | 1)
    count = 0
    points = {}

    def step(mu, addr, size, data):
        nonlocal count
        if addr == sym["point"]:
            points[mu.reg_read(UC_ARM_REG_R0)] = count
        count += 1

    try:
        m.emu_start(sym["exercise"] | 1, sym["point"], count=80000000)
        assert m.reg_read(UC_ARM_REG_PC) == sym["point"]
        m.hook_add(UC_HOOK_CODE, step)
        m.ctl_flush_tb()  # retranslate boot-warmed helpers under the instruction hook
        m.emu_start(sym["point"] | 1, stop, count=5000000)
    finally:
        r = struct.unpack("<27I", m.mem_read(sym["results"], 108))
        print(cpu, "pc", hex(m.reg_read(UC_ARM_REG_PC)), "results", r, "points", points)
    assert m.reg_read(UC_ARM_REG_PC) == stop and r[0] == 6
    assert r[5] == r[8] == r[16] == r[18] == r[21] == r[23] == 0
    assert 0 < r[25] <= 64 and r[26] == 0
    assert (
        r[11] == 24576
        and r[13:16] == (2, 2, 1)
        and 0 < r[17] < r[9]
        and 0 < r[19] < 24576
    )
    data = dict(
        zip(
            [
                "stage",
                "station",
                "surface",
                "job",
                "boot_peak",
                "boot_remaining",
                "boot_brk",
                "dormant_peak",
                "dormant_remaining",
                "live_heap",
                "contexts",
                "shared_stack",
                "live_brk",
                "calls",
                "timeout",
                "held",
                "released",
                "survivor_heap",
                "panic_voices",
                "stack_watermark",
                "page_peak",
                "closed",
                "final_brk",
                "faults",
                "blend",
                "nonzero_samples",
                "panic_samples",
            ],
            r,
            strict=True,
        )
    )
    data["thumb_instructions"] = {
        key: points[end] - points[start]
        for key, start, end in [
            ("direct", 1, 2),
            ("first_callback", 3, 4),
            ("warm_callback", 4, 5),
            ("runaway_close", 6, 7),
            ("panic", 8, 9),
            ("open_both", 2, 3),
            ("first_atlas_block", 10, 11),
            ("next_atlas_block", 12, 13),
            ("switch_six_edges", 14, 15),
        ]
    }
    text, initialized, bss = map(
        int,
        sp.check_output(["arm-none-eabi-size", elf], text=True)
        .splitlines()[1]
        .split()[:3],
    )
    return dict(data, text=text, data=initialized, bss=bss)


result = {
    cpu: exercise(cpu, model)
    for cpu, model in [
        ("cortex-m0plus", UC_CPU_ARM_CORTEX_M0),
        ("cortex-m33", UC_CPU_ARM_CORTEX_M33),
    ]
}
Path("build-r86/arm.json").write_text(json.dumps(result, indent=2) + "\n")
