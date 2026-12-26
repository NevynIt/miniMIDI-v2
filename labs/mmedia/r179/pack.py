"""Fresh media only. Run after Android bank.py in the extracted reference."""
from pathlib import Path
import struct,sys,zlib
out=Path(sys.argv[1])
blob=bytearray(4096)
spans=[]
def append(data):
    spans.append((len(blob),len(data)))
    blob.extend(data)
    blob.extend(bytes(-len(blob)%2048))
gm=Path('content/GM/TimGM6mb.sf2').read_bytes()
assert gm[112:116]==b'smpl' and struct.unpack_from('<I',gm,116)[0]==5764336
append(gm)
pcm=Path('assets/Pocket.pcm').read_bytes()
append(pcm)
pos=0
for i in range(72):
    size=2*struct.unpack_from('<I',pcm,pos)[0]
    pos+=4
    spans.append((spans[1][0]+pos,size))
    pos+=size
assert pos==len(pcm)
for name in ['deps/reference/Crossing.mmp']+sorted(Path('content').glob('*.mmp')):
    append(Path(name).read_bytes())
assert len(spans)==79 and len(blob)<=16<<20
for i,(base,size) in enumerate(spans):
    struct.pack_into('<II',blob,i*8,base,size)
table=b''.join(struct.pack('<I',zlib.crc32(blob[i:i+2048])) for i in range(4096,len(blob),2048))
blob[632:636]=b'M179'
struct.pack_into('<I',blob,636,zlib.crc32(blob[:636]))
with out.open('xb') as f:
    f.write(blob)
    f.seek(16<<20)
    f.write(table)
    f.truncate(38<<20)
print('Pack',len(blob),'immutable bytes, header CRC',hex(zlib.crc32(blob[:636])))
