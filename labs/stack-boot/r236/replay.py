"""R234 check.py call convention and R213 oracle. Execute loader and payload on Arm."""
import json, os, struct, subprocess
from pathlib import Path
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB, UC_HOOK_CODE, arm_const as arm
root=Path(os.environ['BASE'])
gold=list(map(int,(root/'R213/r213/golden.txt').read_text().split()))
from encode import word,encode
def replay(path):
    im=json.loads(path.read_text())
    plan=encode(im)
    Path('build/plan.bin').write_bytes(plan)
    subprocess.run(['build/host','build/plan.bin'],check=True)
    cpu=im['cpu']
    elf='build/'+cpu
    sym={v[2]:int(v[0],16) for line in subprocess.check_output(['arm-none-eabi-nm',elf+'.elf'],text=True).splitlines() if len(v:=line.split())==3}
    c=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
    c.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M0 if cpu=='cortex-m0plus' else arm.UC_CPU_ARM_CORTEX_M33)
    base=im['base']
    sy=im['symbols']
    c.mem_map(base,4096)
    c.mem_write(base,b'\xa7'*4096)
    c.mem_map(0x20030000,16384)
    c.mem_write(0x20030000,Path(elf+'.bin').read_bytes())
    inst,arena,src,block,ret,sp=0x20031000,0x20031040,0x20031100,0x20031800,0x20031f00,0x20033f00
    c.mem_write(src,plan)
    def call(name,*args):
        for i,v in enumerate(args[:4]):c.reg_write(arm.UC_ARM_REG_R0+i,v)
        c.mem_write(sp,word(*args[4:]) or word(0))
        c.reg_write(arm.UC_ARM_REG_SP,sp)
        c.reg_write(arm.UC_ARM_REG_LR,ret|1)
        c.emu_start(sym[name]|1,ret,count=50000)
        assert c.reg_read(arm.UC_ARM_REG_PC)==ret
        return c.reg_read(arm.UC_ARM_REG_R0)
    assert call('mm_init',arena,base,13)==1
    args=(inst,src,arena,base,6 if cpu=='cortex-m0plus' else 8)
    c.mem_write(src,word(2))
    assert call('prepare236',*args)==1
    c.mem_write(src,plan)
    c.mem_write(src+36+6*8,word(base))
    assert call('prepare236',*args)==3
    assert c.mem_read(base,4096)==b'\xa7'*4096
    c.mem_write(src,plan)
    assert call('prepare236',*args)==0
    trace=['ABI refused · unchanged','Overlap refused · unchanged','Copy · '+str(sum(r['bytes'] for r in im['copy'].values()))+' B']
    for name,r in im['zero'].items():
        if name!='table':assert not any(c.mem_read(r['address'],r['bytes']))
    assert c.mem_read(sy['step213'],4)==word(1)
    c.mem_write(sy['step213'],word(2))
    assert c.mem_read(sy['step213'],4)==word(2)
    c.mem_write(sy['step213'],word(1))
    trace+=['Zero · BSS, state and both sinks','Bind · '+im['mode']+' A']
    assert call('advance236',inst,3)==4 and call('run236',inst,block)==0
    for phase in [2,3,4]:assert call('advance236',inst,phase)==0
    trace+=['Init · state ready','Connect · port A','Start · published']
    hits=[]
    addr=sy['envelope']&~1
    c.hook_add(UC_HOOK_CODE,lambda *a:hits.append(1),begin=addr,end=addr)
    for i in range(4):
        ctx=im['mode']=='context'
        if i==2:assert call('route236',inst,1)==(0 if ctx else 1)
        dest='B' if ctx and i>=2 else 'A'
        other=sy['A' if dest=='B' else 'B']
        old=c.mem_read(other,128)
        c.mem_write(block,struct.pack('<QIIII3B',i*32,48000,32,block+24,1-i%2,144 if i==0 else 128,60,90))
        assert call('run236',inst,block)==32
        samples=list(struct.unpack('<32i',c.mem_read(sy[dest],128)))
        assert samples==gold[i*32:i*32+32] and c.mem_read(other,128)==old
        trace.append(f'Frame {32*i} → {dest} · peak {max(map(abs,samples))}')
    assert len(hits)==4 and c.mem_read(sy['blocks213'],4)==word(4)
    assert call('advance236',inst,5)==0 and call('run236',inst,block)==0
    for k,n in [('state',140),('A',128),('B',128)]:assert not any(c.mem_read(sy[k],n))
    for r in im['copy'].values():assert c.mem_read(r['address'],r['bytes']).hex()==r['hex']
    assert c.mem_read(base+832,4096-832)==b'\xa7'*(4096-832)
    return trace+['Stop · state and sinks cleared']
images=sorted((root/'R234/out').glob('*.json'))
assert len(images)==8
Path('build/trace.json').write_text(json.dumps({p.stem:replay(p) for p in images},indent=2)+'\n')
