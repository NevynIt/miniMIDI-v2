import subprocess
from pathlib import Path
import unicorn as u
from unicorn import arm_const as arm
base=0x20000000
end=base+65528
for mode in range(1,6):
 for cpu,model in [('cortex-m0plus',arm.UC_CPU_ARM_CORTEX_M0),('cortex-m33',arm.UC_CPU_ARM_CORTEX_M33)]:
  prefix='out/'+cpu
  syms={row[2]:int(row[0],16) for row in (l.split() for l in subprocess.check_output(['arm-none-eabi-nm',prefix+'.elf'],text=True).splitlines()) if len(row)==3}
  c=u.Uc(u.UC_ARCH_ARM,u.UC_MODE_THUMB|u.UC_MODE_MCLASS)
  c.ctl_set_cpu_model(model)
  c.mem_map(base,65536)
  c.mem_write(base,Path(prefix+'.bin').read_bytes())
  for r,x in [(arm.UC_ARM_REG_SP,end-8),(arm.UC_ARM_REG_LR,end|1),(arm.UC_ARM_REG_R0,mode),(arm.UC_ARM_REG_R1,syms['block'])]:c.reg_write(r,x)
  accesses=[]; ins=[]
  c.hook_add(u.UC_HOOK_CODE,lambda c,a,s,d:ins.append(c.reg_read(arm.UC_ARM_REG_SP)))
  c.hook_add(u.UC_HOOK_MEM_READ|u.UC_HOOK_MEM_WRITE,lambda c,kind,addr,size,val,data:accesses.append((addr,size)))
  c.emu_start(syms['replay']|1,end,count=500000)
  assert c.reg_read(arm.UC_ARM_REG_PC)==end and c.reg_read(arm.UC_ARM_REG_R0)==32
  assert accesses and all(base<=a and a+n<=base+65536 for a,n in accesses)
  assert c.mem_read(syms['window'],64)==Path('out/reference.pcm').read_bytes()[64*(mode-1):64*mode]
  print(cpu,u.__version__,['','tremolo','ring','shape','drive','compress'][mode],len(ins),'instructions',end-8-min(ins),'stack bytes',len(accesses),'data accesses in SRAM only, fixture PCM matches')
