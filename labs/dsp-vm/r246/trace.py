from pathlib import Path
import struct,subprocess,sys,gzip
import unicorn as u
from unicorn import arm_const as arm
F=Path(sys.argv[1])
def table(file):
 return [int(line.strip().rstrip('u,'),0) for line in file.read_text().splitlines()]
import math,cmath
pitch=table(F/'R229/pitch.inc')
raw=Path('out/reference.pcm').read_bytes()
spectra=Path('out/spectrum.pcm').read_bytes()
for i in range(6):
 g=i//2
 stride=2-i%2
 x=struct.unpack_from('<256h',spectra,i*512)
 def mag(k):
  return abs(sum(y*cmath.exp(-2j*math.pi*k*n/256) for n,y in enumerate(x)))/128
 bins=[k*stride for k in range(1,9)]
 amps=[mag(k) for k in bins]
 for n,a in enumerate(amps,1):
  freq=187.5*n*stride
  def peak(hz):return 8192*max(0,1-abs(freq-hz)/375)
  gain=8192/2**(n-1) if not g else (3072 if n==1 else 256)+peak(750 if g==1 else 375)+peak(1875 if g==1 else 1125)/2
  assert abs(a-gain*.9*127/512)<2,(i,n,a,gain)
 leak=max(mag(k) for k in range(129) if k not in bins)
 assert leak<2
 print('profile',g,'Hz',187.5*stride,'Q15 peaks',*[round(a,2) for a in amps],'residual',round(leak,3))
print('Unicorn',u.__version__)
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
   run('pb246',syms['fixture'],syms['block'])
   assert c.reg_read(arm.UC_ARM_REG_R0)==32
   at=g*120128+block*64
   assert c.mem_read(syms['window'],64)==raw[at:at+64]
   for i,key in enumerate([50,57,65,76]):
    voice=syms['fixture']+12+32*i
    phase,amp=struct.unpack('<I20xH',c.mem_read(voice,26))
    assert phase==pitch[key]*32*(block+1)%2**32 and amp==1024*(block+1)
   Path(f'{prefix}-{g}-{block}.pc.gz').write_bytes(gzip.compress(struct.pack('<%dI'%len(pcs),*pcs),mtime=0))
   if block==0:counts[-1].append(len(pcs))
   print(cpu,g,block,len(pcs),'instruction callbacks, PCM/state OK')

import json
Path('out/counts.json').write_text(json.dumps(counts))
