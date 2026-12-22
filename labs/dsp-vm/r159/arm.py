"""Pure CPU only. Compare every byte, in a 12 KiB memory map."""
import hashlib
from pathlib import Path
import re
import subprocess
import sys

from unicorn import (Uc, arm_const as arm, UC_ARCH_ARM, UC_MODE_MCLASS,
                     UC_MODE_THUMB, UC_PROT_READ, UC_PROT_EXEC)

b = Path('build-r159')
target = sys.argv[1]
symbols = subprocess.check_output(['arm-none-eabi-nm', b / (target + '.elf')], text=True)
sym = {m[2]: int(m[1], 16) for m in re.finditer(r'^(\w{8}) \w (\S+)$', symbols, re.M)}
cpu = arm.UC_CPU_ARM_CORTEX_M33 if target == 'm33' else arm.UC_CPU_ARM_CORTEX_M0
c = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
c.ctl_set_cpu_model(cpu)
base, ram, end = 0x10000000, 0x20000000, 0x1000ff00
flash = (b / (target + '.bin')).read_bytes()
c.mem_map(base, 65536, UC_PROT_READ | UC_PROT_EXEC)
c.mem_write(base, flash)
c.mem_map(ram, 12288)
c.mem_write(ram + 8192, b'\xa7' * 4096)


def call(address, n=0):
    c.reg_write(arm.UC_ARM_REG_SP, ram + 12288)
    c.reg_write(arm.UC_ARM_REG_R0, n)
    c.reg_write(arm.UC_ARM_REG_LR, end | 1)
    c.emu_start(address | 1, end, count=5000000)
    assert c.reg_read(arm.UC_ARM_REG_PC) == end
    return c.reg_read(arm.UC_ARM_REG_R0)


# Reproduce C++ startup including the native registry before any rack calls.
for addr in range(sym['__begin'], sym['__end'], 4):
    call(int.from_bytes(c.mem_read(addr, 4), 'little'))
size = call(sym['start'])
assert 0 < size <= 8192
pcm = bytearray()
for t in range(0, 48000, 120):
    p = call(sym['render'], 120)
    assert ram <= p <= ram + 8192 - 480
    pcm += c.mem_read(p, 480)
trace = call(sym['trace'])
stack = len(bytes(c.mem_read(ram + 8192, 4096)).lstrip(b'\xa7'))
assert stack < 4096 and pcm == (b / 'ref.pcm').read_bytes()
assert f'{trace:08x}' in (b / 'ref.txt').read_text() and trace
print(target, 'emulated bytes: player', size, 'flash', len(flash), 'stack watermark',
      stack, 'trace', hex(trace), 'PCM', hashlib.sha256(pcm).hexdigest())
