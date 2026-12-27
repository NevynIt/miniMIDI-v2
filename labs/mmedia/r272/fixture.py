"""Read only pinned R263 fixture records. No runtime format parsing."""
import hashlib,json,struct
from pathlib import Path
root=Path('prepared')
rows=json.loads(Path('manifest.json').read_text())
assert [r['id'] for r in rows]==[101,102,103,201,202]
for i,r in enumerate(rows[:3]):
    blobs=[]
    for part in r['parts']:
        data=(root/part['path']).read_bytes()
        assert hashlib.sha256(data).hexdigest()==part['sha256']
        blobs.append(data)
    if i<2:
        offset,n,hz,begin,end,idx=struct.unpack_from('<5IH',blobs[0],44+12*(len(blobs)-1))
        assert (n,hz,begin,end)==(1600,22050,0,0)
        data=blobs[1+idx][offset:offset+2*n]
        assert len(data)==3200
    else:
        data=blobs[0][44:]
        assert len(data)==192
    print('static const unsigned char sample%d[]={'%i,','.join(map(str,data)),'};')
