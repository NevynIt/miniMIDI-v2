"""Run in a fresh evidence folder. Only synthetic session bytes are exported."""
from rhythm import *
from collections import Counter
import zipfile
import sys
import time
import resource

root = Path(sys.argv[1])
start = time.perf_counter()
fixture = bytearray((i*73+17)%256 for i in range(SIZE))
fixture[:16] = struct.pack('<4sIII', b'RUSE', SIZE, 0, 1)
fixture[16:48] = b'Synthetic offset test'.ljust(32)
fixture[52:55] = bytes([120,50,3])
for i in range(64):
    pos = 740+i*2600
    fixture[pos:pos+256] = bytes([64,6,9,80,7,255,0,0])*32
fixture = bytes(fixture)
Path('synthetic.ncs').write_bytes(fixture)
Path('inspect.html').write_text('\n'.join(report(fixture)), encoding='utf8')


def refuse(fn, *args):
    try:
        fn(*args)
    except ValueError:
        return
    raise AssertionError('unsafe acceptance')


for bad in (b'', fixture[:-1], fixture+b'!', b'USER'+fixture[4:], fixture[:4]+bytes(4)+fixture[8:]):
    refuse(read, bad)
unknown = fixture[:8]+b'!'+fixture[9:]
assert encode(unknown) == unknown
refuse(preview, unknown, 'tempo', 123)
for args in [('mask',64), ('velocity',0), ('flip',128), ('flip',1,-1), ('flip',1,63,32),
             ('grid',2), ('tempo',241), ('swing',19)]:
    refuse(preview, fixture, *args)
assert preview(fixture,'flip',127,63,31)[1]['offset'] == 740+63*2600+253

for name in ('Rhythm','Tracks'):
    path = root/(name+'.zip')
    with path.open('rb') as stream:
        print(name, hashlib.file_digest(stream,'sha256').hexdigest())
    z = zipfile.ZipFile(path)
    sessions = sorted(f for f in z.namelist() if '/Sessions/' in f and f.endswith('.ncs') and not f.startswith('__'))
    rhythm = name == 'Rhythm'
    assert len(sessions) == (16 if rhythm else 31)
    if rhythm:
        slots={int(Path(f).name.split("_")[0]) for f in z.namelist() if '/PCM/' in f and f.endswith('.wav') and not f.startswith('__')}
        print('PCM filenames',len(slots), min(slots),max(slots))
        grid = z.read(next(f for f in z.namelist() if f.endswith('.ncg')))
        print('Grid', len(grid), sha(grid))
        windows = {grid[i:i+8] for i in range(len(grid)-7) if len(set(grid[i:i+8]))>=4}
    cols = [Counter() for _ in range(8)]
    stats = Counter()
    for filename in sessions:
        x = z.read(filename)
        assert len(x)==int.from_bytes(x[4:8],'little')
        assert all(x[i] in (0,1) and not any(x[i+1:i+8]) for i in range(56,696,40))
        stats['scene_headers'] += 16
        stats['tracks_probability7'] += sum(x[i+1]==7 for i in range(740,1636,28))
        stats['rhythm_gate6'] += sum(x[i+1]==6 for i in range(740,996,8))
        stats['timing'] += 40<=x[52]<=240 and 20<=x[53]<=80 and x[54]<=35
        for pos in range(996,len(x)-3,2600):
            stats["stride_trials"]+=1
            stats["stride_matches"]+=x[pos] in (15,30,31) and x[pos+1]==0 and x[pos+2] in (3,5,7) and x[pos+3]==0
        record = dict(path=filename,size=len(x),sha256=sha(x),header=x[:16].hex(),
                      timing=list(x[52:55]),first=x[740:748].hex(),
                      at996=x[996:1000].hex(),at1636=x[1636:1640].hex())
        if not rhythm:
            assert len(x)==160780 and x.startswith(b'USER')
            refuse(read,x)
        else:
            assert encode(x)==x
            a,b=x[167148:167156],x[167190:167518:41]
            record.update(slotA=list(a),slotB=list(b),end=x[-2:].hex())
            stats['slot_matches'] += sum(i==j for i,j in zip(a,b))
            stats['whole_matches'] += a==b
            stats['grid_windows'] += sum(x[i:i+8] in windows for i in range(len(x)-7))
            edits=[]
            for block in range(64):
                p=pattern(x,block)
                stats['settings_'+p[256:260].hex()] += 1
                for j in range(32):
                    row=p[j*8:j*8+8]
                    for counter,v in zip(cols,row):
                        counter[v]+=1
                    assert bool(row[2])==bool(row[3])
                    stats['mask']+=bool(row[2])
                    stats['multi']+=row[2].bit_count()>1
                    stats['flip']+=row[5]!=255
                    stats['flip_without_mask']+=row[5]!=255 and not row[2]
                    if not row[2]:
                        refuse(preview,x,'velocity',99,block,j)
                    elif not edits:
                        for field,value,off in [('tempo',121,52),('swing',51,53),
                           ('mask',9,742+2600*block+8*j),('velocity',81,743+2600*block+8*j),
                           ('flip',42,745+2600*block+8*j)]:
                            value += int(x[off]==value)
                            y,log=preview(x,field,value,block,j)
                            assert y==x[:off]+bytes([value])+x[off+1:]
                            assert preview(encode(y),field,x[off],block,j)[0]==x
                            edits.append(log)
            assert len(edits)==5
            record['edits']=edits
        with open(name+'.jsonl','a') as f:
            print(json.dumps(record),file=f)
    print(name, len(sessions),dict(stats))
    if rhythm:
        for i,c in enumerate(cols):
            print(i,min(c),max(c),c.most_common(5))
print('seconds',time.perf_counter()-start,'peak KiB Linux',resource.getrusage(resource.RUSAGE_SELF).ru_maxrss)
