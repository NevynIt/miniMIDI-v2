"""Execute the full owner, scheduler, loader and installed images on Cortex-M33."""
import os,struct,json,hashlib,subprocess
from pathlib import Path
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_THUMB,UC_MODE_MCLASS,UC_HOOK_MEM_WRITE,arm_const as arm
root=Path(os.environ['BASE'])
gold=list(map(int,(root/'R213/r213/golden.txt').read_text().split()))
plans=[None]+[json.loads((root/f'R234/out/cortex-m33-{mode}-20001000.json').read_text()) for mode in ('context','direct')]
sy={v[2]:int(v[0],16) for line in subprocess.check_output(['arm-none-eabi-nm','build/demo.elf'],text=True).splitlines() if len(v:=line.split())==3}
c=Uc(UC_ARCH_ARM,UC_MODE_MCLASS|UC_MODE_THUMB)
c.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M33)
base=0x20001000
c.mem_map(base,4096)
c.mem_write(base,bytes([0xa7])*4096)
c.mem_map(0x20030000,65536)
c.mem_write(0x20030000,Path('build/demo.bin').read_bytes())
def call(fn,*args):
 for i,x in enumerate(args):c.reg_write(arm.UC_ARM_REG_R0+i,x)
 c.reg_write(arm.UC_ARM_REG_SP,0x20040000)
 c.reg_write(arm.UC_ARM_REG_LR,0x2003c001)
 c.emu_start(sy[fn]|1,0x2003c000,count=100000)
 assert c.reg_read(arm.UC_ARM_REG_PC)==0x2003c000
 return c.reg_read(arm.UC_ARM_REG_R0)
writes=[]
c.hook_add(UC_HOOK_MEM_WRITE,lambda u,k,a,n,v,d:writes.append((a,n)),begin=base,end=base+4095)
rows=[]
phase=0
active=0
for action,line in zip(Path('actions.txt').read_text().splitlines(),Path('golden.csv').read_text().splitlines(),strict=True):
 args=list(map(int,action.split()))
 writes.clear()
 actual=[call('step',*args)]+[call('field',i) for i in range(5)]
 assert actual==list(map(int,line.split(','))),(args,actual,line)
 result,new,loaded,pending,epoch,nxt=actual
 if phase==4:
  for name in ['.text','.port','.entry.amp']:
   sec=plans[active]['copy'][name]
   assert all(a+n<=sec['address'] or a>=sec['address']+sec['bytes'] for a,n in writes)
 if result or args[0]==0:assert not writes
 phase,active=new,loaded
 peak=None
 tag='empty'
 if loaded:
  im=plans[loaded]
  addr=im['symbols']
  port=im['copy']['.port']
  data=c.mem_read(port['address'],port['bytes'])
  assert data.hex()==port['hex']
  tag=hashlib.sha256(data).hexdigest()[:12]
  if not result and args[0]==6:
   assert call('field',5)==32
   pcm=list(struct.unpack('<32i',c.mem_read(addr['A'],128)))
   i=args[3]%128
   assert pcm==gold[i:i+32]
   peak=max(map(abs,pcm))
  if phase==5:
   for key,size in [('state',140),('A',128),('B',128)]:assert not any(c.mem_read(addr[key],size))
 rows.append(dict(command=args,status=result,phase=phase,loaded=loaded,pending=pending,epoch=epoch,next=nxt,port=tag,peak=peak,writes=len(writes)))
assert len({r['port'] for r in rows})==3
print(len(rows),'transitions,',sum(r['peak'] is not None for r in rows),'golden blocks, manager bytes',call('field',6))
Path('build/trace.json').write_text(json.dumps(rows,indent=2)+'\n')
