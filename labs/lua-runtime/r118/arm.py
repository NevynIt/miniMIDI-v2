"""Thumb instruction counts, no emulated timing, USB drivers or peripherals."""

import struct
import subprocess as sp
from pathlib import Path
from unicorn import Uc, UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_MCLASS, UC_MODE_THUMB
from unicorn.arm_const import (
    UC_ARM_REG_LR,
    UC_ARM_REG_MSP,
    UC_ARM_REG_PC,
    UC_ARM_REG_R0,
    UC_CPU_ARM_CORTEX_M33,
)

base = Path("build-r118")
elf = base / "arm"
sym = {}
for line in sp.check_output(["arm-none-eabi-nm", elf], text=True).splitlines():
    p = line.split()
    if len(p) == 3:
        sym[p[2]] = int(p[0], 16)
m = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
m.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M33)
for section, addr, length in [
    ("text", 0x10000000, 2 << 20),
    ("data", 0x20000000, 520 << 10),
]:
    path = base / (section + ".bin")
    sp.run(
        ["arm-none-eabi-objcopy", "-j", "." + section, "-O", "binary", elf, path],
        check=True,
    )
    m.mem_map(addr, length)
    m.mem_write(addr, path.read_bytes())
stop = 0x101FFFF0
m.reg_write(UC_ARM_REG_MSP, 0x20080000)
m.reg_write(UC_ARM_REG_LR, stop | 1)
m.emu_start(sym["exercise"] | 1, sym["point"], count=10000000)
assert m.reg_read(UC_ARM_REG_PC) == sym["point"]
marks = {}
total = 0


def step(mu, addr, size, data):
    global total
    if addr == sym["point"]:
        marks[mu.reg_read(UC_ARM_REG_R0)] = total
    total += 1


m.hook_add(UC_HOOK_CODE, step)
m.ctl_flush_tb()
m.emu_start(sym["point"] | 1, stop, count=3000000)
v = struct.unpack("<14I", m.mem_read(sym["results"], 56))
assert (
    m.reg_read(UC_ARM_REG_PC) == stop
    and v[0] == 1
    and v[8:10] == (1, 69)
    and v[10] == v[7] + 28
    and v[11:13] == (3, 0)
), v
print(
    "M33 bytes · Console %d, Mailbox %d, Line %d, Reply %d, Rack %d, Command %d"
    % v[1:7]
)
print("Stock fixture rows before and after dense edit", v[7], v[10])
for i, name in [
    (0, "idle music owner"),
    (2, "Q music owner"),
    (3, "Q reply on USB owner"),
    (5, "one pitch changed"),
    (7, "all 32 occupied"),
]:
    print("%-23s %d Thumb instructions" % (name, marks[i + 1] - marks[i]))
