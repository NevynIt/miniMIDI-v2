from pathlib import Path
import struct,subprocess,sys,gzip
import unicorn as u
from unicorn import arm_const as arm
F=Path(sys.argv[1])
def table(file):
 return [int(line.strip().rstrip('u,'),0) for line in file.read_text().splitlines()]
wave=table(F/'R208/wave.inc')
pitch=table(F/'R229/pitch.inc')
def signed(x):return (x+32768)%65536-32768
def mul(x,y):return (x*y+16384)//32768
def sample(p):
 pair=wave[(p>>24)&255]
 return signed(pair)+mul(signed(pair>>16),(p>>9)&32767)
def reference(graph,n):
 total=0
 for key,v in [(50,100),(57,90),(65,84),(76,80)]:
  last=0
  for j in range(n+1):
   p=j*pitch[key]
   d=min(j+1,32)*320
   def op(r,x):return sample(p*r+65536*mul(x,d))
   last=sample(p*(7 if graph else 2)+65536*mul(last,3072))
   if graph==0:y=op(1,last)
   if graph==1:y=op(1,op(2,op(3,op(5,op(4,last)))))
   if graph==2:y=int((op(4,last)+op(3,sample(5*p))+2*op(1,sample(2*p)))/4)
  total+=mul(y,(n+1)*v)
 return total
raw=Path('out/reference.pcm').read_bytes()
for g in range(3):
 assert list(struct.unpack_from('<64h',raw,g*120128))==[reference(g,n) for n in range(64)]
print('Independent reference 192 samples OK, Unicorn',u.__version__)
counts=[]
base=0x20000000
end=base+65528
for cpu,model in [('cortex-m0plus',arm.UC_CPU_ARM_CORTEX_M0),('cortex-m33',arm.UC_CPU_ARM_CORTEX_M33)]:
 counts.append([])
 prefix='out/'+cpu
 syms={row[2]:int(row[0],16) for row in (l.split() for l in subprocess.check_output(['arm-none-eabi-nm',prefix+'.elf'],text=True).splitlines()) if len(row)==3}
 for g in range(3):
  c=u.Uc(u.UC_ARCH_ARM,u.UC_MODE_THUMB|u.UC_MODE_MCLASS)
  c.ctl_set_cpu_model(model)
  c.mem_map(base,65536)
  c.mem_write(base,Path(prefix+'.bin').read_bytes())
  def run(name,a,b=0):
   for r,x in [(arm.UC_ARM_REG_SP,end-8),(arm.UC_ARM_REG_LR,end|1),(arm.UC_ARM_REG_R0,a),(arm.UC_ARM_REG_R1,b)]:c.reg_write(r,x)
   c.emu_start(syms[name]|1,end,count=200000)
   assert c.reg_read(arm.UC_ARM_REG_PC)==end
  run('setup',g)
  pcs=[]
  c.hook_add(u.UC_HOOK_CODE,lambda c,pc,size,user:pcs.append(pc))
  for block in range(2):
   pcs.clear()
   if block:c.mem_write(syms['block']+20,bytes(4))
   run('pb245',syms['fixture'],syms['block'])
   assert c.reg_read(arm.UC_ARM_REG_R0)==32
   at=g*120128+block*64
   assert c.mem_read(syms['window'],64)==raw[at:at+64]
   for i,key in enumerate([50,57,65,76]):
    voice=syms['fixture']+12+20*i
    phase,step,last,amp,mod=struct.unpack('<IIhHH',c.mem_read(voice,14))
    assert phase==pitch[key]*32*(block+1)%2**32 and amp==1024*(block+1) and mod==2048
   Path(f'{prefix}-{g}-{block}.pc.gz').write_bytes(gzip.compress(struct.pack('<%dI'%len(pcs),*pcs),mtime=0))
   if block==0:counts[-1].append(len(pcs))
   print(cpu,g,block,len(pcs),'instruction callbacks, PCM/state OK')

import json
Path('out/counts.json').write_text(json.dumps(counts))
