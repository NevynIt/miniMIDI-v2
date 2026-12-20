"""Linked bytes per object. RAM includes initialized .data, excludes heap and stack."""
import re
from pathlib import Path
from collections import Counter
import subprocess
build=Path(__file__).resolve().parent/'build'
def sizes():
    sections=Counter()
    for line in subprocess.check_output(['arm-none-eabi-size','-A',build/'resident.elf'],text=True).splitlines():
        fields=line.split()
        if len(fields)==3 and fields[1].isdigit():
            sections[fields[0]]=int(fields[1])
    totals=dict(flash=sum(sections[s] for s in ('.boot2','.text','.body','.rodata','.binary_info','.data')),
                ram=sum(sections[s] for s in ('.ram_vector_table','.data','.bss')))
    for name in ['lua-5.4.8','wire.cpp.o','main.cpp.o']:
        c=Counter()
        for addr,size,obj in re.findall(r'0x([0-9a-f]+)\s+0x([0-9a-f]+) CMakeFiles/resident.dir/(\S+)',(build/'resident.elf.map').read_text()):
            if not obj.startswith(name):continue
            a,n=int(addr,16),int(size,16)
            if 0x10000000<=a<0x10200000:c['flash']+=n
            if 0x20000000<=a<0x20042000:c['ram']+=n
        totals[name]=dict(c)
    return totals
if __name__=='__main__':print(sizes())
