import csv
import json
import sys
import time
import tracemalloc
import zipfile
from pathlib import Path
from bank import FIELDS, inspect, edit, decode, index, digest

root = Path(sys.argv[1] if len(sys.argv)>1 else '/tmp/minimidi-circuit')


def reject(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError('unexpected acceptance')


def fixture():
    r = bytearray(340)
    r[:16] = b'Synthetic test  '
    for i, (_, low, high) in FIELDS.items():
        r[i] = (low+high)//2
    r[27] = 78
    r[91] = 0x7d
    gap = bytes(range(172))
    return bytes(r)+gap+bytes(340)+gap+bytes(r)


data = fixture()
Path('example.cpb').write_bytes(data)
assert decode(inspect(data)[2])['lfo1.fade']==3
assert edit(data,2,64,63,64)==data[:1088]+b'@'+data[1089:]
for args in [(1,64,0,1),(3,64,63,64),(-1,64,63,64),(0,91,125,1),
             (0,27,78,0),(0,64,55,1),(0,205,35,71),(0,64,63,128)]:
    reject(edit,data,*args)
for x in [b'', data[:-1], data+b'x', data[:512], bytes(4436)]:
    reject(inspect,x)
reject(edit,b'\xff'*340,0,64,255,1)
reject(edit,data[:36]+b'\x1e'+data[37:],0,64,63,64)
for n in range(1,9):
    assert len(inspect(bytes(512*(n-1)+340)))==n
assert index('Tracks/X/Patches/15_PATCHBANK.cpb')==15
reject(index,'Tracks/X/Patches/16_PATCHBANK.cpb')
Path('fields.json').write_text(json.dumps(dict(sorted(FIELDS.items())),indent=1)+'\n')
if '--synthetic' in sys.argv:
    print('Synthetic checks passed')
    sys.exit()

paths = {}
records = []
gaps = []
for title, expected in [('Tracks','2b58c7c4e4b1190a2c30ad9205143390ed671bae8fadd1ad0f6907b6d545e898'),
                        ('Rhythm','a46c9a995d7cfa00d6589975f5169cbcc45c1d46d91417082c0c55ce879f0a99')]:
    path = root/(title+'.zip')
    assert digest(path.read_bytes())==expected
    with zipfile.ZipFile(path) as z:
        names = [s for s in z.namelist() if not s.startswith('__MACOSX/') and s.lower().endswith('.cpb')]
        assert len(names)==(32 if title=='Tracks' else 0)
        for name in sorted(names):
            assert name not in paths
            index(name)
            paths[name]=z.read(name)

with open('banks.csv','w',newline='') as f:
    out=csv.writer(f,lineterminator='\n')
    out.writerow('path bytes sha256 records last_start cutoff_before cutoff_after edited_sha256'.split())
    for name,b in paths.items():
        rows=inspect(b)
        records.extend(rows)
        gaps.extend(b[i:i+172] for i in range(340,len(b),512))
        assert b''.join(r+b[j*512+340:(j+1)*512] for j,r in enumerate(rows))==b
        for slot,r in enumerate(rows):
            assert len(decode(r))==len(FIELDS)+10
            for i,(_,lo,hi) in FIELDS.items():
                old=r[i]
                new=old+1 if old<hi else old-1
                change=edit(b,slot,i,old,new)
                at=slot*512+i
                assert change[:at]==b[:at] and change[at]==new and change[at+1:]==b[at+1:]
                assert edit(change,slot,i,new,old)==b
        old=r[64]
        new=old^1
        out.writerow([name,len(b),digest(b),len(rows),slot*512,old,new,digest(edit(b,slot,64,old,new))])
assert len(records)==245 and len(set(records))==216 and gaps==[bytes([255])*172]*213
with open('ranges.csv','w') as f:
    print('offset,min,max,distinct',file=f)
    for i,c in enumerate(zip(*records)):
        print(i,min(c),max(c),len(set(c)),sep=',',file=f)
print(len(records), 'records', len(FIELDS),'editable offsets',len(records)*len(FIELDS),'reversible edits')
b=next(iter(paths.values()))
tracemalloc.start()
edit(b,7,64,b[3648],b[3648]^1)
print('Python traced peak bytes for one edit',tracemalloc.get_traced_memory()[1])
tracemalloc.stop()
start=time.perf_counter()
for _ in range(1000):
    edit(b,7,64,b[3648],b[3648]^1)
print('mean us',round((time.perf_counter()-start)*1000,2))
