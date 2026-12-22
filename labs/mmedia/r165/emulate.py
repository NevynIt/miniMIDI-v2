"""Run the linked RP2040 player and concert with a model of ROM, SIO and flash."""
from pathlib import Path
import struct
import subprocess
import sys
import unicorn as u
from unicorn import arm_const as a

work = Path(sys.argv[1])
elf = work/'arm/crossing.elf'
sym = {w[2]: int(w[0],16) for line in subprocess.check_output(
    ['arm-none-eabi-nm',elf],text=True).splitlines() if len(w:=line.split())==3}
rom, ram, end = 0x10000000, 0x20000000, 0x101fff00
sp = sym['__StackTop']
c = u.Uc(u.UC_ARCH_ARM, u.UC_MODE_THUMB|u.UC_MODE_MCLASS)
c.ctl_set_cpu_model(a.UC_CPU_ARM_CORTEX_M0)
c.mem_map(rom, 2<<20, u.UC_PROT_READ|u.UC_PROT_EXEC)
c.mem_map(ram, sp-ram)
c.mem_write(rom, elf.with_suffix('.bin').read_bytes())
read = lambda addr,n: bytes(c.mem_read(addr,n))
c.mem_write(sym['__data_start__'], read(sym['__etext'],sym['__data_end__']-sym['__data_start__']))
c.mem_write(sp-32768,b'\xa7'*32768)
def hook(name,fn):
    addr = sym[name]
    c.hook_add(u.UC_HOOK_CODE,fn,begin=addr,end=addr)
def model(cpu,address,size,kind):
    x,y,z,t = (cpu.reg_read(a.UC_ARM_REG_R0+i) for i in range(4))
    if kind=='__wrap_memcpy':
        if z: cpu.mem_write(x,read(y,z))
    elif kind=='__wrap_memset':
        if z: cpu.mem_write(x,bytes([y&255])*z)
    elif kind=='__wrap___ctzsi2':
        cpu.reg_write(a.UC_ARM_REG_R0,(x&-x).bit_length()-1 if x else 32)
    elif kind.startswith('__wrap___aeabi_d'):
        left,right=struct.unpack('<dd',struct.pack('<4I',x,y,z,t))
        value={'dmul':lambda:left*right,'ddiv':lambda:left/right,'dadd':lambda:left+right,
               'dsub':lambda:left-right}[kind.split('_')[-1]]()
        for i,v in enumerate(struct.unpack('<2I',struct.pack('<d',value))):
            cpu.reg_write(a.UC_ARM_REG_R0+i,v)
    elif kind=='watchdog_update' or kind.startswith('mutex_'):
        pass
    elif kind.startswith('flash_'):
        dest=rom+x
        erase=kind=='flash_range_erase'
        n=y if erase else z
        unit=4096 if erase else 256
        assert sym['scratch']<=dest and dest+n<=sym['scratch']+1466368
        assert dest%unit==0 and n%unit==0
        data=b'\xff'*n if erase else read(y,n)
        if not erase:
            assert ram<=y and y+n<=sp
            assert all(old&new==new for old,new in zip(read(dest,n),data))
        cpu.mem_write(dest,data)
    else:
        wide='ldiv' in kind
        bits=64 if wide else 32
        if wide: x,y=x+(y<<32), z+(t<<32)
        if 'u' not in kind.split('aeabi_')[1]:
            x -= (x>>(bits-1))<<bits
            y -= (y>>(bits-1))<<bits
        q=abs(x)//abs(y)
        if (x<0)!=(y<0): q=-q
        r=x-q*y
        for i,v in enumerate([q,q>>32,r,r>>32] if wide else [q,r]):
            cpu.reg_write(a.UC_ARM_REG_R0+i,v&0xffffffff)
    cpu.reg_write(a.UC_ARM_REG_PC,cpu.reg_read(a.UC_ARM_REG_LR))
for name in ['__wrap___aeabi_dmul','__wrap___aeabi_dadd','__wrap___aeabi_dsub','__wrap___aeabi_ddiv','__wrap_memcpy','__wrap_memset','__wrap___ctzsi2','flash_range_erase',
             'flash_range_program','watchdog_update','mutex_enter_blocking','mutex_exit']+['__wrap___aeabi_'+k+'divmod' for k in ('i','ui','l','ul')]:
    c.hook_add(u.UC_HOOK_CODE,model,name,begin=sym[name],end=sym[name])

def call(fn,*args):
    stack=sp-32
    c.reg_write(a.UC_ARM_REG_SP,stack)
    c.reg_write(a.UC_ARM_REG_LR,end|1)
    for i,v in enumerate(args[:4]): c.reg_write(a.UC_ARM_REG_R0+i,v)
    for i,v in enumerate(args[4:]): c.mem_write(stack+4*i,struct.pack('<I',v))
    try:
        c.emu_start(sym[fn]|1,end,timeout=30000000)
        assert c.reg_read(a.UC_ARM_REG_PC)==end
    except Exception:
        pc=c.reg_read(a.UC_ARM_REG_PC)
        print(fn,hex(pc),hex(c.reg_read(a.UC_ARM_REG_LR)),max((v,n) for n,v in sym.items() if v<=pc))
        raise
    return c.reg_read(a.UC_ARM_REG_R0)

console=sym['_ZL7console']
player=sym['_ZL6player']
media=sym['_ZL5media']
def cmd(s):
    buf=sym['__end__']+8192
    c.mem_write(buf,s.encode()+b'\0')
    v=call('_ZN6pizero7ConsoleIN3hat4PicoEE3runEPKc',console,buf)
    ans=read(v,96).split(b'\0')[0]
    assert ans==b'ok',(s,ans)
def start(address,length):
    for name in sym:
        if name.startswith('_GLOBAL__sub_I_'): call(name)
    src=[0,length,0,0,0,address]
    c.mem_write(media,struct.pack('<6I',*src))
    assert call('_ZN5mm1646Player4openEN5mm1616SourceE',player,*src)
def tick():
    call('_ZN6pizero7ConsoleIN3hat4PicoEE4tickEv',console)
pcm=bytearray()
last=[]
def capture(cpu,address,size,data):
    if last:
        pcm.extend(read(*last))
    last[:]=[cpu.reg_read(a.UC_ARM_REG_R1),4*cpu.reg_read(a.UC_ARM_REG_R2)]
hook('_ZN5mm1646Player6renderEPsj',capture)
# Model an observer in the unused end of mapped ROM. The R164 Host
# callback is immediately after context in the 32-bit Player ABI.
pristine=read(ram,sp-ram)
events=bytearray()
def observe(cpu,address,size,data):
    event=read(cpu.reg_read(a.UC_ARM_REG_R2),11)
    at=struct.unpack_from('<Q',event)[0]
    events.extend(struct.pack('<QB',at-48,cpu.reg_read(a.UC_ARM_REG_R1)&255)+event[8:])
    cpu.reg_write(a.UC_ARM_REG_PC,cpu.reg_read(a.UC_ARM_REG_LR))
c.hook_add(u.UC_HOOK_CODE,observe,begin=end+4,end=end+4)
start(sym['crossing_mmp'],sym['crossing_end']-sym['crossing_mmp'])
tick()
assert read(*last)==bytes(192)
last.clear()
c.mem_write(player+4,struct.pack('<I',end+5))
cmd('prepare tape')
cmd('on')
cmd('concert')
gold=(work/'inputs/R164/build/take.pcm').read_bytes()
for i in range(6334):
    tick()
    if i%500==499:
        assert pcm[-192:]==gold[len(pcm)-192:len(pcm)],i
assert events==(work/'inputs/R164/build/events.bin').read_bytes()
assert pcm[:304000*4]==gold[:304000*4]
n=call('_ZN6pizero5Media4saveERN5mm1646PlayerEj',media,player,1)
after=(work/'inputs/R164/reference/After.mmp').read_bytes()
assert n==len(after) and read(sym['scratch']+409600,n)==after,n
print('M0 linked concert: 59 exact events, 304000 exact frames and both takes saved, exact',n,'bytes')
print('Stack touched',len(read(sp-32768,32768).lstrip(b'\xa7')),'of 32768 bytes, no IRQ load')

# Synthetic restart, retaining only the project saved by the ARM player.
c.mem_write(ram,pristine)
start(sym['scratch']+409600,n)
last.clear()
pcm.clear()
tick()
assert read(*last)==bytes(192)
last.clear()
cmd('on')
for undo in (False,True):
    if undo: cmd('undo')
    cmd('loop')
    for _ in range(1000): tick()
    cmd('stop')
pcm.extend(read(*last))
assert pcm==gold[304000*4:]
print('M0 stopped reopen, exact 48000-frame overdub and 48000-frame Undo from saved flash')
print('Reopen stack touched',len(read(sp-32768,32768).lstrip(b'\xa7')),'of 32768 bytes, no IRQ load')
