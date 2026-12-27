"""Linked Thumb output compared with the same independent page fixtures."""

import struct, subprocess, sys
from pathlib import Path
from gold import lines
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
obj = base + 4096
ram = obj + 512
text = ram + 1024
end = base + 4000
sp = base + 8192
m.mem_map(base, 12288)
m.mem_write(base, Path(binary).read_bytes())


def call(name, *args):
    m.reg_write(a.UC_ARM_REG_SP, sp)
    m.reg_write(a.UC_ARM_REG_LR, end | 1)
    for i, x in enumerate((obj, *args)):
        if i < 4:
            m.reg_write(a.UC_ARM_REG_R0 + i, x)
        else:
            m.mem_write(sp + 4 * (i - 4), struct.pack("<I", x))
    m.emu_start(symbols[name] | 1, end, count=200000)
    assert m.reg_read(a.UC_ARM_REG_PC) == end and m.reg_read(a.UC_ARM_REG_SP) == sp
    return m.reg_read(a.UC_ARM_REG_R0)


assert call("oled_init", ram, 1024) == 0
for i in range(5):
    rows, invert = lines(i)
    for j, row in enumerate(rows):
        m.mem_write(text, row.encode() + b"\0")
        assert call("oled_line", j, text, len(row), int(j in invert)) == 0
    for n in range(33):
        r = call("oled_step")
        if r == 5:
            break
        assert r in (6, 7)
    else:
        raise AssertionError("no idle")
    assert m.mem_read(ram, 1024) == Path(f"golden/{i}.page").read_bytes()
print(cpu, "PASS linked Thumb 5 frames")
