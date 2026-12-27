"""One controlled mutation per fresh copy. All offsets are zero based."""
from pathlib import Path
import json
import tempfile
import bank, rhythm, tracks
from pack187 import patch, read, require, sha, write

PINS = {h: Path(n).stem for h,n in (line.split() for line in
        Path('inputs.sha256').read_text().splitlines())}


def events(data):
    notes = []
    if data.startswith(b'USER'):
        p = tracks.Session(data).pattern(0,0)
        end = data[p['offset']]
        for step, row in enumerate(p['steps'][:end+1]):
            for slot, note in enumerate(row['slots']):
                if row['mask'] & (1 << slot):
                    notes.append([step, note['delay'], note['pitch'],
                                  note['velocity'], note['gate'] & 127])
    else:
        p = rhythm.pattern(data,0)
        end = p[256]
        for step in range(end+1):
            pitch,gate,mask,vel = p[8*step:8*step+4]
            for tick in range(6):
                if mask & (1 << tick) and vel:
                    notes.append([step,tick,pitch,vel,gate])
    return dict(notes=notes, steps=end+1, bpm=data[52])


def mutate(data, reverse=False):
    if data.startswith(b'USER'):
        s = tracks.Session(data)
        step = events(data)['notes'][0][0]
        field = f'0.0.{step}.0.pitch'
        off = tracks.field(field)[0]
        new, changes = s.preview(**{field:data[off]+(-2 if reverse else 2)})
        return new, field, changes[0]['offset']
    if data.startswith(b'RUSE'):
        new, change = rhythm.preview(data,'velocity',96 if reverse else 48,0,0)
        return new, 'block 0 step 0 velocity', change['offset']
    a,b = (42,43) if reverse else (43,42)
    require(bank.decode(bank.inspect(data)[7])['filter.cutoff']==a,'unexpected slot')
    return bank.edit(data,7,64,a,b), 'slot 7 filter.cutoff', 7*512+64


def preview(source, pick=0):
    source=Path(source)
    require(source.is_file() and source.stat().st_size<=64*1024*1024,'archive size')
    raw = source.read_bytes()
    pin = sha(raw)
    require(pin in PINS, 'Select an unmodified Tracks.zip or Rhythm.zip from the guide.')
    root = PINS[pin]+'/'
    with tempfile.TemporaryDirectory() as td:
        snapshot=Path(td)/'source.zip'
        snapshot.write_bytes(raw)
        tree=read(snapshot)
    paths = sorted(n for n in tree if n.startswith(root) and '/Sessions/00_' in n
                   and n.endswith('.ncs'))
    if root=='Tracks/':
        paths.append(root+'00_Circuit Tracks Factory Pack/Patches/00_PATCHBANK.cpb')
        require(bank.index(paths[-1])==0,'wrong bank')
    require(0<=pick<len(paths),'invalid selection')
    path = paths[pick]
    old = tree[path]
    new,field,i = mutate(old)
    candidate = patch(tree,path,sha(old),[(i,new[i:i+1])])
    require(candidate[path]==new and old[i]!=new[i] and mutate(new,True)[0]==old,
            'unexpected span or irreversible preview')
    report = dict(archive=pin, archiveBytes=len(raw), paths=paths, path=path,
                  files=sum(v is not None for v in tree.values()), field=field,
                  offset=i,length=1,before=old[i],after=new[i],size=len(old),
                  source=sha(old),result=sha(new))
    if path.endswith('.ncs'):
        report.update(original=events(old), edited=events(new))
    report['approval'] = sha(json.dumps(report,sort_keys=True).encode())
    return report,tree,candidate


def save(plan, approval, dest):
    r,tree,candidate = plan
    require(r['approval']==approval,'preview changed')
    write(candidate,dest)
    back = read(dest)
    name = r['path']
    require(back==candidate and mutate(back[name],True)[0]==tree[name],
            'reparse failed')
    if 'edited' in r:
        require(events(back[name])==r['edited'],'pattern mismatch')
    require({**back,name:tree[name]}==tree,'unrelated change')


def compare(a,b):
    # Raw files or complete native trees, including unknown entries.
    def load(p):
        return read(p) if p.is_dir() or p.suffix.lower()=='.zip' else {'file':p.read_bytes()}
    left,right = load(Path(a)),load(Path(b))
    for name in sorted(left.keys()|right.keys()):
        if name not in left or name not in right:
            yield dict(path=name,status='added' if name in right else 'removed')
            continue
        x,y = left[name],right[name]
        if x==y:
            continue
        if None in (x,y):
            yield dict(path=name,status='type changed')
            continue
        yield dict(path=name,sizes=[len(x),len(y)],source=sha(x),result=sha(y))
        i = 0
        while i<max(len(x),len(y)):
            if i<min(len(x),len(y)) and x[i]==y[i]:
                i+=1
                continue
            start=i
            while i-start<32 and i<max(len(x),len(y)) and x[i:i+1]!=y[i:i+1]:
                i+=1
            yield dict(offset=start,length=i-start,before=x[start:i].hex(),after=y[start:i].hex())


if __name__=='__main__':
    import sys
    _,mode,*args=sys.argv
    if mode=='diff':
        for row in compare(*args):
            print(json.dumps(row))
    elif mode=='fixture':
        dest=Path(args[0])
        dest.mkdir()
        data=bytearray(rhythm.SIZE)
        data[:8]=b'RUSE'+len(data).to_bytes(4,'little')
        data[12]=1
        data[52:54]=bytes([120,50])
        data[998]=3
        data[740:748]=bytes([60,6,1,96,7,255,0,0])
        data[-4:]=b'R191'
        (dest/'before.ncs').write_bytes(data)
        (dest/'after.ncs').write_bytes(mutate(bytes(data))[0])
    else:
        plan=preview(args[0],int(args[1]))
        if mode=='save':
            save(plan,*args[2:])
        else:
            require(mode=='preview','unknown command')
            print(json.dumps(plan[0],indent=2))
