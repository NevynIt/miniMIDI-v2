"""Run the linked fixture in a flat zero-initialized SRAM model."""

import csv, subprocess, sys
from pathlib import Path
import unicorn as u
from unicorn import arm_const as a

cpu, elf, binary = sys.argv[1:]
symbols = {
    r[2]: int(r[0], 16)
    for line in subprocess.check_output(
        ["arm-none-eabi-nm", elf], text=True
    ).splitlines()
    if len(r := line.split()) == 3
}
m = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_THUMB | u.UC_MODE_MCLASS)
m.ctl_set_cpu_model(
    a.UC_CPU_ARM_CORTEX_M33 if cpu == "cortex-m33" else a.UC_CPU_ARM_CORTEX_M0
)
base = 0x20000000
end = base + 0x3E000
sp = base + 0x40000
m.mem_map(base, 0x40000)
m.mem_write(base, Path(binary).read_bytes())


def call(name, arg=0):
    m.reg_write(a.UC_ARM_REG_SP, sp)
    m.reg_write(a.UC_ARM_REG_LR, end | 1)
    m.reg_write(a.UC_ARM_REG_R0, arg)
    m.emu_start(symbols[name] | 1, end, count=10000)
    assert m.reg_read(a.UC_ARM_REG_PC) == end and m.reg_read(a.UC_ARM_REG_SP) == sp
    return m.reg_read(a.UC_ARM_REG_R0)


for row in csv.reader(Path("golden.csv").read_text().splitlines()):
    t, k, *v = map(int, row)
    if k == 0:
        assert call("start", t) == 1
    if k < 4:
        assert call("block") == 0
        assert [call("readout", i) for i in range(3)] == v[:3]
        assert [call("sample", k * 32 + i) for i in range(32)] == [
            x & 0xFFFFFFFF for x in v[3:]
        ]
    else:
        for i in range(520):
            assert call("work") == (3 if i == 519 else 2)
            assert call("block") == 1
        assert [call("power", i) for i in range(65)] == v
print(cpu, "PASS linked PCM, levels, spectrum and interleaving")
