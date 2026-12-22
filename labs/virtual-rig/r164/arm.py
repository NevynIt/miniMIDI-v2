"""Run Arm machine code in Unicorn, using R160's synthetic media approach."""
from pathlib import Path
import re, subprocess, sys
from unicorn import Uc,arm_const as arm, UC_ARCH_ARM, UC_MODE_MCLASS,UC_MODE_THUMB, UC_PROT_READ,UC_PROT_EXEC

b=Path('build')
target=sys.argv[1]
symbols=subprocess.check_output(['arm-none-eabi-nm',b/(target+'.elf')],text=True)
sym={m[2]:int(m[1],16) for m in re.finditer(r'^(\w{8}) \w (\S+)$',symbols,re.M)}
base,ram,end=0x10000000,0x20000000,0x1007ff00
cpu=arm.UC_CPU_ARM_CORTEX_M33 if target=='m33' else arm.UC_CPU_ARM_CORTEX_M0
flash=(b/(target+'.bin')).read_bytes()
c=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
c.ctl_set_cpu_model(cpu)
c.mem_map(base,512*1024,UC_PROT_READ|UC_PROT_EXEC)
c.mem_write(base,flash)
c.mem_map(ram,160*1024)
c.mem_map(0x11000000,8388608)
c.mem_write(sym['__data_start'],bytes(c.mem_read(sym['__data_src'],sym['__data_end']-sym['__data_start'])))
c.mem_write(ram+131072,b'\xa7'*32768)

def call(fn,*args):
    address=fn if isinstance(fn,int) else sym[fn]
    c.reg_write(arm.UC_ARM_REG_SP,ram+160*1024)
    for i,arg in enumerate(args):
        c.reg_write(arm.UC_ARM_REG_R0+i,arg)
    c.reg_write(arm.UC_ARM_REG_LR,end|1)
    try:
        c.emu_start(address|1,end,timeout=120000000)
    except Exception:
        print('PC',hex(c.reg_read(arm.UC_ARM_REG_PC)))
        raise
    assert c.reg_read(arm.UC_ARM_REG_PC)==end
    return c.reg_read(arm.UC_ARM_REG_R0)

for i in range(sym['__begin'],sym['__end'],4):
    call(int.from_bytes(c.mem_read(i,4),'little'))
source=Path('reference/Crossing.mmp').read_bytes()
c.mem_write(call('input'),source)
rc=call('start',len(source),127)
assert not rc,rc
for name,fn,size in [('take.pcm','audio',400000*4),('events.bin','trace',call('rows')*12),('After.mmp','output',call('sizeOut'))]:
    expect=(b/name).read_bytes()
    actual=c.mem_read(call(fn),size)
    assert len(expect)==size
    if actual!=expect:
        raise AssertionError((name,next(i for i in range(size) if actual[i]!=expect[i])))
watermark=len(bytes(c.mem_read(ram+131072,32768)).lstrip(b'\xa7'))
assert watermark<32768
print(target,'emulated flash',len(flash),'static RAM',sym['end']-ram,'player',call('footprint'),
      'stack watermark',watermark,'exact events, stereo and saved project')
