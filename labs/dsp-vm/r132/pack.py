"""Pin only a row digest per object. Neither the registry nor any executable is linked into Alpha."""
from pathlib import Path
import csv, hashlib, json, re, struct, subprocess, zlib
b=Path("build-r132")
root=b/"folder"
assets=root/"Modules"
expected={"ATLAS.IDX","LICENSE.txt","manifest.json","presets.json","state.json","Modules"}
expected.update(f"Modules/M{i:03}.ARM" for i in range(130))
if root.is_symlink() or any(p.is_symlink() or str(p.relative_to(root)) not in expected for p in root.rglob("*")):
    raise SystemExit("Unexpected entry in generated fixture directory")
assets.mkdir(parents=True,exist_ok=True)
o=b/"modules.o"
data=o.read_bytes()
header=subprocess.check_output(["arm-none-eabi-objdump","-h",o],text=True)
sects={}
for name,length,offset in re.findall(r"^\s*\d+ \.(\S+)\s+(\w+)\s+\w+\s+\w+\s+(\w+)",header,re.M):
    start=int(offset,16)
    sects[name]=data[start:start+int(length,16)]
names=["Felt","Glass","Pale","Amber","Velvet","Night","Paper","Cold","Deep","Dust","Warm","Silver","Blue","Wild","Soft","Neon"]
family=["Organ","Bells","Reed","Vox","Keys","Pluck","Pipe","Brass"]
rel={}
for line in (b/"links.txt").read_text().splitlines():
    m=re.match(r"RELOCATION RECORDS FOR \[\.(\S+)\]",line)
    if m: section=m[1]
    if "R_ARM" not in line: continue
    at,kind,which=line.split()
    assert section.startswith("graph") and kind=="R_ARM_ABS32"
    pos=int(at,16)
    assert pos%4==0 and sects[section][pos:pos+4]==bytes(4)
    rel.setdefault(section,[]).append((pos,*{"packedLut":(0,0),"envelope":(1,1)}[which]))
def sha(raw): return hashlib.sha256(raw).digest()
def blob(raw): return "{"+",".join(str(v) for v in raw)+"}"
def write(path,d):
    (root/path).write_text(json.dumps(d,indent=2)+"\n")
records=[]
rows=[]
bodies=set()
for slot,key in enumerate(["rodata.packedLut","gain"]+["graph"+str(i) for i in range(128)]):
    code=sects[key]
    fixes=rel.get(key,[])
    assert len(code)<=1024 and len(code)%4==0
    assert (not fixes if slot<2 else sorted(x[1:] for x in fixes)==[(0,0),(1,1)])
    assert sha(code) not in bodies
    bodies.add(sha(code))
    program=slot-2
    title=["Sine 256","Envelope"][slot] if slot<2 else names[program//8]+" "+family[program%8]
    path=f"Modules/M{slot:03}.ARM"
    obj=code+b"".join(struct.pack("<HHH",*f) for f in fixes)
    (root/path).write_bytes(obj)
    assert len(title)<16
    row=struct.pack("<4sHHHHBBBB16s32s",b"NA01",0x2350,0x3502,len(code),len(obj),slot,slot!=0,len(fixes),
                    3 if slot>=2 else 0,title.encode(),sha(obj))
    records.append(row)
    rows.append([slot,program if slot>=2 else "",title,path,len(code),len(fixes),sha(obj).hex()])
idx=b"".join(records)
(root/"ATLAS.IDX").write_bytes(idx)
# Extend the R90 folder with a native bank, relative assets and separate state.
m=json.loads((b/"labs/mmedia/r90/manifest.json").read_text())
s=json.loads((b/"labs/mmedia/r90/state.json").read_text())
write("state.json",dict(id="atlas",version=s["version"],revision=1,program=0,level=80))
write("presets.json",[dict(name="Intimate",level=52),dict(name="Stage",level=80)])
(root/"LICENSE.txt").write_bytes((b/"labs/mmedia/LICENSE").read_bytes())
def asset(path):
    x=(root/path).read_bytes()
    return dict(path=path,bytes=len(x),crc32=f"{zlib.crc32(x):08x}")
m.update(id="atlas",assets=dict(index=asset("ATLAS.IDX"),presets=asset("presets.json"),license=asset("LICENSE.txt")),
         native=dict(format="NA01",programs=128,shared=2,target="RP2350-M33",abi="3502",objects="Modules/M%03u.ARM"))
write("manifest.json",m)
manifest=(root/"manifest.json").read_bytes()
assert len(manifest)<=1024
(b/"pins.hpp").write_text("#pragma once\n#include <cstdint>\nnamespace atlas {\n"+
    "inline constexpr uint8_t lock[130][32]={\n"+",\n".join(map(blob,map(sha,records)))+"};\n"+
    f"inline constexpr unsigned manifestSize={len(manifest)};\ninline constexpr uint8_t folderHash[]={blob(sha(manifest))};\n}}\n")
with open(b/"objects.csv","w") as f:
    w=csv.writer(f,lineterminator="\n")
    w.writerow(["slot","program","name","path","body_B","relocations","sha256"])
    w.writerows(rows)
paths=[p for p in sorted(root.rglob('*')) if p.is_file()]
assert {str(p.relative_to(root)) for p in paths}==expected-{"Modules"}
# Seed only these exact paths. All files are newly compiled or public.
(b/"paths.txt").write_text("".join(str(p.relative_to(root))+"\n" for p in paths))
exe=sum(row[4] for row in rows[1:])
assert exe>65536
print("128 programs, 2 level presets, %d unique executable bytes incl. envelope, %d index bytes"%(exe,len(idx)))
