from pathlib import Path
import struct,subprocess
import linker as link
import audit as a
from audit import u,arm
a.verify()
a.ENTRIES=('mix_pb267','scale267')
raw=Path('out/reference.pcm').read_bytes()

def image(cpu,base):
 prefix='out/'+cpu+'-'
 path=Path(prefix+format(base,'x')+'.elf')
 parts=[]
 for name in ['mixed','scale']:
    obj=prefix+name+'.o'
    subprocess.run(['arm-none-eabi-objcopy','-O','binary','-j','.text',obj,obj+'.bin'],check=True)
    parts.append(Path(obj+'.bin').read_bytes())
 helper=base+len(parts[0])
 symbols=link.resolve([{'mix_pb267':base+1},{'scale267':helper+1}],['scale267'])
 rel=subprocess.check_output(['arm-none-eabi-readelf','-r',prefix+'mixed.o'],text=True)
 row,=[r.split() for r in rel.splitlines() if 'R_ARM' in r]
 assert row[2]=='R_ARM_THM_CALL' and row[-1]=='scale267'
 off=int(row[0],16)
 code=bytearray(b''.join(parts))
 assert code[off:off+4]==link.branch(-4)
 code[off:off+4]=link.fix(row[2],base+off,symbols['scale267'],-4)
 assert code==path.with_suffix('.bin').read_bytes()
 # Both conditional branch aliases have the same two successors as bne.
 decoded=a.decode(path)
 graph={pc:(n,'bne' if op in ('blt','bcs') else op,args) for pc,(n,op,args) in decoded.items()}
 cut=(base+0xc0,base+0xa0) if cpu=='cortex-m0plus' else (base+0xb4,base+0x96)
 a.contract=lambda im:{cut:31}
 im={'symbols':symbols}
 seen,calls,cuts=a.graph(graph,im)
 assert calls=={base+off:helper}
 bad=dict(graph)
 bad[base+off]=(base+off+2,'blx','r2')
 try:a.graph(bad,im)
 except ValueError as e:assert 'unknown target' in str(e)
 else:raise AssertionError
 cap=len(seen)*32
 core=u.Uc(u.UC_ARCH_ARM,u.UC_MODE_THUMB|u.UC_MODE_MCLASS)
 core.ctl_set_cpu_model(a.MODELS[cpu])
 core.mem_map(base,4096)
 core.mem_write(base,bytes(code))
 sp=base+4088
 end=base+4092
 def step(c,pc,size,d):
    assert pc in seen
    pcs.append(pc)
    assert c.reg_read(arm.UC_ARM_REG_SP)>=sp-64
 def access(c,kind,addr,size,value,d):
    assert any(lo<=addr and addr+size<=hi for lo,hi in ranges)
    if kind==u.UC_MEM_WRITE:assert ctx+64<=addr<ctx+136 or sp-64<=addr<sp
 core.hook_add(u.UC_HOOK_CODE,step)
 core.hook_add(u.UC_HOOK_MEM_READ|u.UC_HOOK_MEM_WRITE,access)
 counts=[]
 for i in range(16):
    ctx=base+1024+256*(i%2)
    b=base+2048
    ranges=[(base,base+len(code)),(ctx,ctx+136),(b,b+27),(sp-64,sp)]
    record=raw[i*276:(i+1)*276]
    if i<2:core.mem_write(ctx,record[:136])
    assert core.mem_read(ctx,136)==record[:136]
    core.mem_write(b,struct.pack('<QIIII',32*(i//2),48000,32,b+24,record[139])+record[136:139])
    for reg,val in [(arm.UC_ARM_REG_R0,ctx),(arm.UC_ARM_REG_R1,b),(arm.UC_ARM_REG_LR,end+1),(arm.UC_ARM_REG_SP,sp)]:core.reg_write(reg,val)
    pcs=[]
    core.emu_start(base+1,end,count=cap)
    assert core.reg_read(arm.UC_ARM_REG_PC)==end and core.reg_read(arm.UC_ARM_REG_R0)==(32 if i<12 else 0)
    assert core.mem_read(ctx,136)==record[140:]
    assert pcs.count(cut[1])==(32 if i<12 else 0)
    counts.append(len(pcs))
 manifest=dict(version=1,cpu=cpu,base=base,entry=base+1,helper=helper+1,bytes=len(code),sha256=a.sha(path.with_suffix(".bin")),context_bytes=136,frames=32,rate=48000,events=1,observed=counts,cap=cap,strict=False)
 path.with_suffix(".json").write_text(a.json.dumps(manifest,indent=2)+"\n")
 print(cpu,hex(base),'BL',hex(base+off),'to',hex(helper),'16 matches, max',max(counts),'cap',cap)
for cpu in a.MODELS:
 for base in (0x20001000,0x20018000):image(cpu,base)
