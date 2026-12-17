"""Optional instruction-level functional test, no USB device access or cycle simulation."""

from pathlib import Path
import struct
import subprocess as sp
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS
from unicorn.arm_const import (
    UC_ARM_REG_MSP,
    UC_ARM_REG_LR,
    UC_ARM_REG_PC,
    UC_ARM_REG_PSP,
)

elf = "build-pico/exercise.elf"
sp.run(
    [
        "arm-none-eabi-g++",
        "-std=c++20",
        "-mcpu=cortex-m0plus",
        "-mthumb",
        "-Os",
        "-nostartfiles",
        "-Iinclude",
        "-DMM_LUA=1",
        "-DMM_DSP=0",
        "-DMM_LEASE_STACK=1",
        "-DPICO_ON_DEVICE=1",
        "tests/arm.cpp",
        "build-pico/libmm.a",
        "build-pico/libupstream.a",
        "-Ttests/arm.ld",
        "-Wl,--gc-sections",
        "--specs=nosys.specs",
        "-o",
        elf,
    ],
    check=True,
)
sym = {}
for line in sp.check_output(["arm-none-eabi-nm", elf], text=True).splitlines():
    args = line.split()
    if len(args) == 3:
        sym[args[2]] = int(args[0], 16)
m = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
rom = 0x10000000
ram = 0x20000000
m.mem_map(rom, 2 << 20)
m.mem_map(ram, 264 << 10)
for name, base in [("text", rom), ("data", ram)]:
    path = Path("build-pico/" + name + ".bin")
    sp.run(
        ["arm-none-eabi-objcopy", "-j", "." + name, "-O", "binary", elf, path],
        check=True,
    )
    m.mem_write(base, path.read_bytes())
stop = rom + 0x1FFFF0
m.reg_write(UC_ARM_REG_MSP, ram + 256 * 1024)
m.reg_write(UC_ARM_REG_LR, stop | 1)
try:
    m.emu_start(sym["exercise"] | 1, stop, count=80000000)
finally:
    r = struct.unpack("<20I", m.mem_read(sym["results"], 80))
    print("Arm probe", r)
    print(
        "PC %08x, MSP %08x, PSP %08x"
        % (
            m.reg_read(UC_ARM_REG_PC),
            m.reg_read(UC_ARM_REG_MSP),
            m.reg_read(UC_ARM_REG_PSP),
        )
    )
assert m.reg_read(UC_ARM_REG_PC) == stop and r[0] == 4
assert 0 < r[1] < r[2] < r[3] and r[4:7] == (24576, 1, 0)
assert r[7] > 0 and r[8:11] == (8, 0, 0) and 0 < r[11] < 24576
assert r[12:16] == (1, 1, 104 * 1024, 0) and r[18] == 0 and r[19] == 2748
print(
    "Three independent shells, interrupt, Orbit and full-delay admission passed under Arm emulation"
)
