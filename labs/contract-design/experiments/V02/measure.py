from pathlib import Path
import struct,subprocess
import unicorn as u
from unicorn import arm_const as a
base=0x20000000
end=base+65528
score=Path('out/pcm').read_bytes()
print("cpu slots width text table bank owner bss calls attack held steal release idle stack")
for cpu,model in [('cortex-m0plus',a.UC_CPU_ARM_CORTEX_M0),('cortex-m33',a.UC_CPU_ARM_CORTEX_M33)]:
 offset=0
 for n in (1,3,8):
  size=n*4+64
  for w in sorted({1,n}):
   stem=f'out/{cpu}-{n}-{w}'
   binary=Path(stem+'.bin').read_bytes()
   syms={x[3]:(int(x[0],16),int(x[1],16)) for l in subprocess.check_output(['arm-none-eabi-nm','-S',stem+'.elf'],text=True).splitlines() if len(x:=l.split())==4}
   c=u.Uc(u.UC_ARCH_ARM,u.UC_MODE_THUMB|u.UC_MODE_MCLASS)
   c.ctl_set_cpu_model(model)
   c.mem_map(base,65536)
   c.mem_write(base,binary)
   def invoke(name,arg):
    for reg,v in [(a.UC_ARM_REG_SP,end-8),(a.UC_ARM_REG_LR,end|1),(a.UC_ARM_REG_R0,arg)]:c.reg_write(reg,v)
    c.emu_start(syms[name][0]|1,end,count=1000000)
    assert c.reg_read(a.UC_ARM_REG_PC)==end and c.reg_read(a.UC_ARM_REG_R0)==1
   invoke('boot',0)
   counts=[]
   stack=[0]
   def record(c,pc,size,d):
    pcs.append(pc)
    stack[0]=max(stack[0],end-8-c.reg_read(a.UC_ARM_REG_SP))
   for k in range(72):
    i=offset+k*size
    c.mem_write(syms['commands'][0],score[i:i+n*4])
    pcs=[]
    measure=k in (0,1,2,6,71)
    if measure:c.ctl_flush_tb();h=c.hook_add(u.UC_HOOK_CODE,record)
    invoke('run',k)
    if measure:
     c.hook_del(h)
     assert pcs.count(syms['selected_pb'][0])==n//w,(stem,k,len(pcs),pcs[:3])
     assert pcs.count(syms['sound'][0])==(0 if k==71 else n)
     counts.append(len(pcs))
    assert c.mem_read(syms['pcm'][0],64)==score[i+n*4:i+size],(stem,k)
   table=syms['_ZN6voices6sharedE'][1]
   assert table==1536
   owner=struct.unpack('<I',c.mem_read(syms['_ZL10ownerBytes'][0],4))[0]
   print(cpu,n,w,len(binary)-table-4,table,syms['bank'][1],owner,sum(syms[k][1] for k in ('pcm','bank','commands')),n//w,*counts,stack[0])
  offset+=72*size
 assert offset==len(score)
