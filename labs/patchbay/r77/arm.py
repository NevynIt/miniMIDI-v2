"""Measure the same internal-storage prototype on two Arm instruction sets."""
import csv
from pathlib import Path
import subprocess as sp

out=Path('../build-r77')
base=out/'base'
rows=[]
for chip,isa in [('rp2350','-mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=softfp'),
                 ('rp2040','-mcpu=cortex-m0plus -mfloat-abi=soft')]:
    for tag,root,parts in [('R75',base,['src/engine.cpp','r75/bridge.cpp','r75/footprint.cpp']),
                           ('R77',Path('..'),['src/engine.cpp','r75/bridge.cpp',
                                              'r77/order.cpp','r77/footprint.cpp'])]:
        total=[0,0,0]
        sizes={}
        for src in parts:
            obj=out/(chip+'-'+tag+'-'+Path(src).stem+'.o')
            sp.run(['arm-none-eabi-g++',*isa.split(),'-mthumb','-std=c++17','-Os','-fno-exceptions',
                    '-fno-rtti','-ffunction-sections','-fdata-sections','-fstack-usage',
                    '-DPATCHBAY_FIXED16=1','-I'+str(root/'include'),'-I../build-r75',
                    '-I../build-r75/build/r48','-c',root/src,'-o',obj],check=True)
            sizes_line=sp.check_output(['arm-none-eabi-size',obj],text=True).splitlines()[1].split()
            total=[a+int(b) for a,b in zip(total,sizes_line)]
            if src.endswith('footprint.cpp'):
                for line in sp.check_output(['arm-none-eabi-nm','-S',obj],text=True).splitlines():
                    f=line.split()
                    if len(f)==4 and f[2]=='B':
                        sizes[f[3]]=int(f[1],16)
        assert sum(sizes.values())==total[2] and sizes['engine']==42456
        if tag=='R75':
            old=total
        rows.append(dict(cpu=chip,version=tag,text=total[0],data=total[1],bss=total[2],
                         engine=sizes['engine'],bridge=sizes['bridge'],order=sizes.get('order',0),
                         extraBss=total[2]-old[2],extraText=total[0]-old[0]))
with (out/'memory.csv').open('w') as f:
    writer=csv.DictWriter(f,fieldnames=rows[0].keys(),lineterminator='\n')
    writer.writeheader()
    writer.writerows(rows)
print((out/'memory.csv').read_text())
