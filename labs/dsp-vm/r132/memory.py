"""Count bytes of actual verified rows, payloads and active pages at each prefix."""
from pathlib import Path
import csv, struct, hashlib, json
out=Path('build-r132')
objects=list(csv.DictReader((out/'objects.csv').open()))
idx=(out/'folder/ATLAS.IDX').read_bytes()
assert len(idx)==64*len(objects)
pcm=(out/'catalogue.pcm').read_bytes()
assert len(pcm)==128*384*2
assert len(set(pcm[i:i+768] for i in range(0,len(pcm),768)))==128
with (out/'growth.csv').open('w') as f:
    w=csv.writer(f,lineterminator='\n')
    w.writerow(['programs','executables_B','index_B','pins_B','largest_read_B','stage_B','pages_after_scan','evictions'])
    seen=set()
    biggest=0
    size=0
    for i,row in enumerate(objects):
        x=(out/'folder'/row['path']).read_bytes()
        span=idx[i*64:(i+1)*64]
        assert hashlib.sha256(x).digest()==span[-32:]
        body=int(row['body_B'])
        assert struct.unpack_from('<HH',span,8)==(body,len(x))
        biggest=max(biggest,len(x))
        if i:
            assert x[:body] not in seen
            seen.add(x[:body])
            size+=body
        if i-1 in (1,8,16,32,62,64,128):
            w.writerow([i-1,size,len(idx[:64*(i+1)]),32*(i+2),biggest,1092,min(i+1,64),max(i+1-64,0)])
print((out/'growth.csv').read_text())
print('First D4 attack difference at sample',next(i for i in range(384) if pcm[2*i:2*i+2]!=pcm[127*768+2*i:127*768+2*i+2]))
