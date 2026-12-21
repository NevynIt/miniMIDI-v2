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
    folder = Path("build-r93") / cpu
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
        m.emu_start(sym["exercise"] | 1, sym["point"], count=20000000)
        assert m.reg_read(UC_ARM_REG_PC) == sym["point"]
        m.hook_add(UC_HOOK_CODE, step)
        m.ctl_flush_tb()
        m.emu_start(sym["point"] | 1, stop, count=20000000)
    finally:
        r = struct.unpack("<27I", m.mem_read(sym["results"], 108))
        print(cpu, "pc", hex(m.reg_read(UC_ARM_REG_PC)), r, points)
    assert m.reg_read(UC_ARM_REG_PC) == stop and r[0] == 5
    assert 0 < r[9] < r[12] and r[10] == r[25] == 0 and r[13] == 24576
    assert r[14:24] == (3, 4, 4, 10, 10, 11, 2, 2, 2, 1)
    assert 0 < r[11] <= r[24] < 120 * 1024
    data = dict(
        zip(
            [
                "stage",
                "station",
                "rack",
                "bank",
                "recorder",
                "patchbay",
                "bridge",
                "snapshot_source",
                "macro_source",
                "lua_peak",
                "idle",
                "first_brk",
                "shared_peak",
                "shared_stack",
                "same_snapshot_rev",
                "same_macro_rev",
                "retry_rev",
                "same_snapshot_graph",
                "same_macro_graph",
                "retry_graph",
                "snapshot_releases",
                "macro_releases",
                "retry_releases",
                "rejected",
                "final_brk",
                "closed",
                "with_console_peak",
            ],
            r,
            strict=True,
        )
    )
    data["thumb_instructions"] = {
        name: points[i + 1] - points[i]
        for i, name in zip(
            range(0, 8, 2), ["steady", "scene", "both", "rejected"], strict=True
        )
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
        ("cortex-m33", UC_CPU_ARM_CORTEX_M33),
        ("cortex-m0plus", UC_CPU_ARM_CORTEX_M0),
    ]
}
Path("build-r93/arm.json").write_text(json.dumps(result, indent=2) + "\n")
