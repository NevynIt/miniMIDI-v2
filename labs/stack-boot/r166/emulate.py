"""Execute the release image's musical path with mapped flash and internal SRAM only."""
from pathlib import Path
import sys,subprocess,re,hashlib
from unicorn import Uc, arm_const as arm, UC_ARCH_ARM, UC_MODE_MCLASS,UC_MODE_THUMB, UC_PROT_READ,UC_PROT_EXEC
alt=len(sys.argv)>2
b=Path("build")/(("boot-" if alt else "")+sys.argv[1])
sym={n:int(v,16) for v,n in re.findall(r'^(\w{8}) \w (\S+)$',subprocess.check_output(['arm-none-eabi-nm',b/'crossing.elf'],text=True),re.M)}
base,ram,end=0x10000000,0x20000000,0x100ff000
cpu=arm.UC_CPU_ARM_CORTEX_M33 if sys.argv[1]=='r9_weact' else arm.UC_CPU_ARM_CORTEX_M0
rom=(b/'crossing.bin').read_bytes()
c=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
c.ctl_set_cpu_model(cpu)
c.mem_map(base,1024*1024,UC_PROT_READ|UC_PROT_EXEC)
c.mem_write(base,rom)
sp=sym['__StackTop']
c.mem_map(ram,sp-ram)
c.mem_write(sym['__data_start__'],bytes(c.mem_read(sym['__etext'],sym['__data_end__']-sym['__data_start__'])))
c.mem_write(sp-32768,b'\xa7'*32768)
def call(fn,*args):
    c.reg_write(arm.UC_ARM_REG_SP,sp)
    for i,arg in enumerate(args): c.reg_write(arm.UC_ARM_REG_R0+i,arg)
    c.reg_write(arm.UC_ARM_REG_LR,end|1)
    try:
        c.emu_start(sym[fn]|1,end,timeout=10000000)
        assert c.reg_read(arm.UC_ARM_REG_PC)==end
    except Exception:
        pc=c.reg_read(arm.UC_ARM_REG_PC)
        print(fn,'PC',hex(pc),'LR',hex(c.reg_read(arm.UC_ARM_REG_LR)),max(((v,n) for n,v in sym.items() if v<=pc),default=None))
        raise
    return c.reg_read(arm.UC_ARM_REG_R0)
def cmd(s):
    buf=sym['__end__']+4096
    c.mem_write(buf,s.encode()+b'\0')
    v=call('action',buf)
    return bytes(c.mem_read(v,100)).split(b'\0')[0]
def render(n):
    return b''.join(bytes(c.mem_read(call('nextBlock'),192)) for _ in range(n))
for f in sym:
    if f.startswith('_GLOBAL__sub_I_'): call(f)
assert call('openSong')
if alt:
    take=Path(sys.argv[2]).read_bytes()
    assert cmd('enable')==b'local only'
    for i in [0,1]:
        if i:assert cmd('undo')==b'ok'
        assert cmd('loop')==b'ok'
        data=render(1000)
        assert any(data) and data==take[(304000+i*48000)*4:(352000+i*48000)*4]
        assert cmd('stop')==b'ready'
    print(sys.argv[1],'alternate SDK image with WASM generation 4, ARM exact 48000-frame overdub then 48000-frame Undo from flash')
    sys.exit(0)
assert not any(render(1))
assert cmd('enable')==b'local only'
assert cmd('note 1 60 101')==b'ready'
first=render(60)
assert any(first)
assert hashlib.sha256(first).hexdigest()=='4a199f319c5a35e3d701188a12b1ab80e940a5edaeecad50245818ff65b15406'
assert cmd('note 1 60 0')==b'ready'
assert cmd('mute')==b'ready' and not any(render(4))
assert cmd('enable')==b'local only'
assert cmd('print 100')==b'take exceeds RAM'
assert cmd('print 3')==b'ok'
assert cmd('note 1 61 96')==b'ready'
render(20)
assert cmd('note 1 61 0')==b'ready'
render(10)
assert cmd('stop')==b'ready'
assert cmd('off 1')==b'OK'
assert cmd('loop')==b'ok'
lap=render(30)
assert any(lap) and lap==render(30)
assert cmd('on 2')==b'OK'
assert cmd('dub')==b'ok'
assert cmd('note 2 72 84')==b'ready'
render(20)
assert cmd('note 2 72 0')==b'ready'
render(10)
assert cmd('stop')==b'ready' and cmd('off 2')==b'OK'
assert cmd('loop')==b'ok' and render(30)!=lap
assert cmd('stop')==b'ready' and cmd('undo')==b'ok'
assert cmd('loop')==b'ok' and render(30)==lap
print('ARM short tape 1440 frames, source freed, two laps exact, overdub changed, undo exact')
stack=len(bytes(c.mem_read(sp-32768,32768)).lstrip(b'\xa7'))
assert stack<32768
print(b.name,'Unicorn SDK image, constructors, MMP1, quiet, enable, C4, release, mute, stack watermark',stack,'note SHA256',hashlib.sha256(first).hexdigest())
