"""No board startup. Synthetic CPU map adapted from R159 arm.py."""
from pathlib import Path
import re
import subprocess
import sys
from unicorn import (Uc, arm_const as arm, UC_ARCH_ARM, UC_MODE_MCLASS,
                     UC_MODE_THUMB, UC_PROT_READ, UC_PROT_EXEC)

b, target = Path(sys.argv[1]), sys.argv[2]
symbols = subprocess.check_output(['arm-none-eabi-nm', b / (target + '.elf')], text=True)
sym = {m[2]: int(m[1], 16) for m in re.finditer(r'^(\w{8}) \w (\S+)$', symbols, re.M)}
cpu = arm.UC_CPU_ARM_CORTEX_M33 if target == 'm33' else arm.UC_CPU_ARM_CORTEX_M0
base, ram, end = 0x10000000, 0x20000000, 0x1001ff00
flash = (b / (target + '.bin')).read_bytes()

def call(address, n=0, m=0):
    c.reg_write(arm.UC_ARM_REG_SP, ram + 40960)
    c.reg_write(arm.UC_ARM_REG_R0, n)
    c.reg_write(arm.UC_ARM_REG_R1, m)
    c.reg_write(arm.UC_ARM_REG_LR, end | 1)
    c.emu_start(address | 1, end, timeout=60000000)
    assert c.reg_read(arm.UC_ARM_REG_PC)==end
    return c.reg_read(arm.UC_ARM_REG_R0)

for reload in [0,1]:
    c = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    c.ctl_set_cpu_model(cpu)
    c.mem_map(base, 131072, UC_PROT_READ | UC_PROT_EXEC)
    c.mem_write(base, flash)
    c.mem_map(ram, 40960)
    c.mem_map(0x11000000, 8388608)
    c.mem_write(ram+32768,b'\xa7'*8192)
    for addr in range(sym['__begin'], sym['__end'], 4):
        call(int.from_bytes(c.mem_read(addr, 4), 'little'))
    project=(b/'ref.bin').read_bytes()
    ptr=call(sym['archive'])
    if reload:
        c.mem_write(ptr,project)
    rc=call(sym['start'],127 if reload else 48,reload)
    assert rc==0,rc
    pcm=(b/('reload.pcm' if reload else 'full.pcm')).read_bytes()
    assert c.mem_read(call(sym['pcm']),len(pcm))==pcm
    assert c.mem_read(ptr,len(project))==project
    trace=call(sym['eventTrace'])
    assert trace==[0xdb655a8a,0x7c4f6473][reload]
    stack=len(bytes(c.mem_read(ram+32768,8192)).lstrip(b'\xa7'))
    assert stack<8192
    print(target,'emulated reload',reload,'player',call(sym['footprint']),'flash',len(flash),
          'stack watermark',stack,'trace',hex(trace),'exact project and stereo PCM')
