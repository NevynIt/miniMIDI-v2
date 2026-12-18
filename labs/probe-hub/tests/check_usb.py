"""Check actual linked USB descriptor bytes, including interface associations."""
import subprocess
import sys
import struct
from pathlib import Path
import tempfile

elf=sys.argv[1]
table=subprocess.check_output(["arm-none-eabi-nm","-S",elf],text=True)
def symbol(name):
    for line in table.splitlines():
        if line.endswith(" "+name):
            addr,size,*_=line.split()
            return int(addr,16),int(size,16)
    raise RuntimeError(name)
addr,n=symbol("desc_configuration")
with tempfile.TemporaryDirectory() as d:
    from_file=Path(d)/"config"
    subprocess.run(["arm-none-eabi-objcopy","-O","binary","-j",".data",elf,str(from_file)],check=True)
    sections=subprocess.check_output(["arm-none-eabi-objdump","-h",elf],text=True)
    base=int(next(l.split()[3] for l in sections.splitlines() if l.split()[1:2]==[".data"]),16)
    data=from_file.read_bytes()[addr-base:addr-base+n]
assert len(data)==n==struct.unpack_from("<H",data,2)[0] and data[4]==9
eps=set()
interfaces=[]
pairs=[]
used=256
while data:
    size,kind=data[:2]
    assert 2<=size<=len(data)
    if kind==5:
        ep=data[2]
        assert ep not in eps and 0<(ep&127)<=15
        eps.add(ep)
        used+=128 if data[3]==2 else 64
    elif kind==4:
        interfaces.append((data[2],data[5],data[8]))
    elif kind==11:
        pairs.append(tuple(data[2:4]))
    data=data[size:]
assert pairs==[(1,2),(3,2),(5,2),(7,2)]
assert interfaces==[(0,255,4)]+[p for i in range(4) for p in ((2*i+1,2,i+5),(2*i+2,10,0))]
assert len(eps)==14 and used<4096
print(f"{elf}: 5 functions, {len(interfaces)} interfaces, {len(eps)} non-control endpoints, DPRAM {used}/4096")

