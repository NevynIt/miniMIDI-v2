from pathlib import Path
exec(Path('emulate.py').read_text().split("assert cmd('note 1 60 101')")[0])
from unicorn import UC_HOOK_CODE
for i in [0,1,3,6]:
 for j in range([0,0,1,3][[0,1,3,6].index(i)],i): assert cmd('note 1 %d 90'%(60+j))==b'ready'
 render(3)
 count=0
 def hook(*args):
  global count
  count+=1
 c.ctl_flush_tb()
 h=c.hook_add(UC_HOOK_CODE,hook)
 render(1)
 c.hook_del(h)
 print(i,'voices',count,'M33 emulated instructions per ms, USB excluded')
