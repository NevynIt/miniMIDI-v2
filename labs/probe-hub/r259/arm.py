"""Run the linked fixture in a flat zero-initialized SRAM model."""

import csv, hashlib, subprocess, sys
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
    m.emu_start(symbols[name] | 1, end, count=20000000)
    assert m.reg_read(a.UC_ARM_REG_PC) == end and m.reg_read(a.UC_ARM_REG_SP) == sp
    return m.reg_read(a.UC_ARM_REG_R0)


assert call("start") == 1
hashes = Path("frames.sha256").read_text().splitlines()
for i, row in enumerate(csv.reader(Path("golden.csv").read_text().splitlines())):
    op, rc, *fields = map(int, row)
    if op == 257:
        call("advance")
    else:
        assert call("apply_one" if op == 256 else "sample", op) == rc
    assert [call("field", j) for j in range(12)] == fields
    addr = call("paint")
    assert addr and hashlib.sha256(m.mem_read(addr, 115200)).hexdigest() == hashes[i], i
print(cpu, "40 linked states and RGB565 frames match")
