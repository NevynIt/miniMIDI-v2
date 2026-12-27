"""Smoke linked Thumb images with the same v1 data layout. No cycle model."""

import struct, subprocess, sys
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
ring = base + 4096
clock = ring + 256
sink = clock + 128
link = sink + 128
end = base + 3072
sp = base + 8192
m.mem_map(base, 12288)
m.mem_write(base, open(binary, "rb").read())
m.mem_write(clock, struct.pack("<QII", 32, 48000, 32))


def call(name, *args):
    m.reg_write(a.UC_ARM_REG_SP, sp)
    m.reg_write(a.UC_ARM_REG_LR, end | 1)
    for i, x in enumerate(args):
        if i < 4:
            m.reg_write(a.UC_ARM_REG_R0 + i, x)
        else:
            m.mem_write(sp + 4 * (i - 4), struct.pack("<I", x))
    m.emu_start(symbols[name] | 1, end, count=5000)
    assert m.reg_read(a.UC_ARM_REG_PC) == end and m.reg_read(a.UC_ARM_REG_SP) == sp
    return m.reg_read(a.UC_ARM_REG_R0)


def words(addr, n):
    return struct.unpack("<%dI" % n, m.mem_read(addr, 4 * n))


call("diag_irq", ring)
for i in range(9):
    assert call("diag_log", ring, clock, i, i == 8, 1) == (2 if i == 8 else 0)
assert words(ring + 136, 4) == (1, 9, 1, 1)
assert call("diag_step", ring, sink, link, 1, 1) == 3
call("mc_reset", link, 1, 1)
for i in range(5):
    assert call("diag_step", ring, sink, link, 1, 1) == (2 if i == 4 else 0)
assert words(ring, 2) == (4, 8)
print(cpu, "PASS linked Thumb IRQ, full, detached, TX busy")
