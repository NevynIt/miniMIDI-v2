"""Offline R241 manifest adapter. Paths never enter the request lane."""
import hashlib,json,re,struct,sys,zlib
from pathlib import Path
w=Path(sys.argv[1])
root=w/'prepared'
rows=[]
def add(key,name,kind,parts,module=0):
    rows.append(dict(id=key,name=name,format=kind,bank=kind,program=len(rows),
                     module=module,parts=[dict(path=k,bytes=len(b),sha256=hashlib.sha256(b).hexdigest()) for k,b in parts]))

for key,path,title in [(101,'sound.mmi','Wood SF2'),(102,'wood.mmi','Wood loose DS')]:
    b=(root/path).read_bytes()
    magic,size,crc,count=struct.unpack_from('<4sIIH',b)
    assert magic==b'MMI1' and size==len(b) and crc==zlib.crc32(b[12:]) and 0<count<4
    parts=[(path,b)]
    for i in range(count):
        size,crc,at=struct.unpack_from('<III',b,32+i*12)
        name=b[at:b.index(0,at)].decode()
        assert name in ('Light.sf2','Wood.dspreset','Waves/Wood.wav')
        data=(root/name).read_bytes()
        assert len(data)==size and crc==zlib.crc32(data)
        parts.append((name,data))
    add(key,title,1,parts)
add(103,'Stereo ramp',3,[('stereo.wav',(root/'stereo.wav').read_bytes())])
lines=(w/'plans.inc').read_text().splitlines()
for i,name in enumerate(('Pulse context','Pulse direct')):
    values=list(map(int,re.findall(r'\d+', '\n'.join(lines[1+12*i:13+12*i]))))
    assert values[:2]==[1,8] and values[4]==1-i and len(values)==29+1024
    blob=struct.pack('<29I',*values[:29])+bytes(values[29:])
    add(201+i,name,2,[(f'R255/{i+1}',blob)],i+1)
(w/'manifest.json').write_text(json.dumps(rows,indent=2)+'\n')
with (w/'items.inc').open('w') as f:
    for r in rows:
        hashes=','.join('{{'+','.join(map(str,bytes.fromhex(p['sha256'])))+'}}' for p in r['parts'])
        print('{%d,%d,%d,%d,%d,%d,"%s",{%s}},'%(r['id'],r['module'],r['bank'],r['program'],r['format'],len(r['parts']),r['name'],hashes),file=f)
