"""Call only CPU functions of the Alpha ELF. No MMIO, timing inference or device."""
import csv, hashlib, os, re, struct, subprocess
from pathlib import Path
from unicorn import UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB, UC_PROT_READ, UC_PROT_EXEC, UC_HOOK_BLOCK, Uc, UcError
from unicorn import arm_const as arm

out=Path('build-r132')
elf=out/'alpha/atlas.elf'
vol=(out/'ATLAS.FAT').read_bytes()
flash=(out/'alpha/atlas.bin').read_bytes()
def inspect(command,*args):
    return subprocess.check_output(['arm-none-eabi-'+command,*args,elf],text=True)
sym={m[2]:int(m[1],16) for m in re.finditer(r'^(\w{8}) \w (\S+)$',inspect('nm','-n'),re.M)}
arena=sym['_ZN3r355arenaE']
assert arena%1024==0
rows=list(csv.DictReader((out/'objects.csv').open()))
for row in rows:
    body=(out/'folder'/row['path']).read_bytes()[:int(row['body_B'])]
    assert body not in flash
assert not any(re.fullmatch(r'program\d+|packedLut|envelope',s) for s in sym)
c=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
c.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M33)
base,volume,ram,end,sp=0x10000000,0x10200000,0x20000000,0x2007c000,0x20081f00
c.mem_map(base,0x20000,UC_PROT_READ|UC_PROT_EXEC)
c.mem_map(volume,0x40000,UC_PROT_READ)
c.mem_map(ram,0x82000)
c.mem_write(base,flash)
size,addr,source=map(lambda x:int(x,16),re.search(r'\.data\s+(\w+)\s+(\w+)\s+(\w+)',inspect('objdump','-h')).groups())
c.mem_write(addr,flash[source-base:source-base+size])
c.mem_write(sp-8192,b'\xa7'*8192)
print(f"Alpha ELF flash {len(flash)} B, .data {size} B, no bodies of 130 objects present. Arena {arena:#x}")
pages=set()
def entry(cpu,pc,n,_):
    if (pc-arena)%1024==0:
        pages.add((pc-arena)//1024)
c.hook_add(UC_HOOK_BLOCK,entry,begin=arena,end=arena+65535)
def call(name,a=0,b=0):
    if os.path.lexists('/tmp/minimidi-watch-20261219/STOP'): raise SystemExit('STOP')
    c.reg_write(arm.UC_ARM_REG_SP,sp)
    c.reg_write(arm.UC_ARM_REG_LR,end|1)
    c.reg_write(arm.UC_ARM_REG_R0,a)
    c.reg_write(arm.UC_ARM_REG_R1,b)
    try:
        c.emu_start(sym[name]|1,end,count=50000000 if name=='atlas_open' else 5000000)
    except UcError as ex:
        print(name,a,b,ex,'pc',hex(c.reg_read(arm.UC_ARM_REG_PC)), 'lr',hex(c.reg_read(arm.UC_ARM_REG_LR)))
        raise
    assert c.reg_read(arm.UC_ARM_REG_PC)==end, (name,a,hex(c.reg_read(arm.UC_ARM_REG_PC)))
    return c.reg_read(arm.UC_ARM_REG_R0)
def stack():
    return len(bytes(c.mem_read(sp-8192,8192)).lstrip(b'\xa7'))
assert call('atlas_open')==4 and not call('atlas_audio')
c.mem_write(volume,vol[:-1]+bytes([vol[-1]^1]))
assert call('atlas_open')==4 and not call('atlas_scan') and not pages
c.mem_write(volume,vol)
rc=call('atlas_open')
assert rc==0,rc
print('No volume and corrupt volume refused. Cold load stack high water',stack())
def verify(test,loops):
    ref=(out/(test+'.pcm')).read_bytes()
    pcm=bytearray()
    pages.clear()
    h=2166136261
    for i in range(loops):
        if test=='concert':
            assert not call('atlas_prepare',i)
            ptr=call('atlas_audio',i)
        else:
            ptr=call('atlas_scan',i//8,i%8)
        assert ptr
        block=c.mem_read(ptr,96)
        assert block==ref[i*96:(i+1)*96],(test,i,block[:12].hex(),ref[i*96:i*96+12].hex())
        for x in struct.unpack('<48H',block):h=((h^x)*16777619)&0xffffffff
        pcm+=block
    assert pcm==ref
    print(test,len(pcm)//2,'samples exact. FNV16 %08x'%h,'stack high water',stack(),'B. Executed pages',sorted(pages) if len(pages)<12 else len(pages))
    if test=='catalogue': assert len(pages)==63
    assert stack()<8192
    (out/('m33-'+test+'.pcm')).write_bytes(pcm)
verify('concert',5000)
assert call('atlas_open')==0
verify('catalogue',1024)
print('Alpha player SHA256',hashlib.sha256(flash).hexdigest())
