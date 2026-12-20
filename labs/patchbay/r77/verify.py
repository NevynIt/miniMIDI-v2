"""Differential replay. Compare every output byte, then verify semantics independently."""
import csv
import hashlib
import struct
import subprocess
import sys
from pathlib import Path
from scores import OUT, base, cases, ideal

if not __debug__:
    sys.exit('Enable assertions for the comparator')
IN=Path('../build-r75')
RESULTS=OUT/'results'
RESULTS.mkdir(exist_ok=True)
SLOTS=base['slots']
ops=['send','arrive','drop','queue']
edits='none move detach attach panic resume back reject boost clean'.split()
labels='none attack release sustained pedal stale duplicate orphan muted full invalid changed dropped silenced resumed queued held overflow gap expired cancelled history-full'.split()
paths=['Offline','USB','TDM']
with (OUT/'base/r75/results/summary.csv').open() as f:
    golden={row['case']:row for row in csv.DictReader(f)}
with (OUT/'base/r75/results/events.csv').open() as f:
    originals=list(csv.DictReader(f))

data=bytearray(SLOTS*364)
dry=(IN/'dry.pcm').read_bytes()
for k in range(SLOTS):
    struct.pack_into('<I',data,k*364,k)
    struct.pack_into('<32i',data,k*364+236,*struct.unpack_from('<32h',dry,k*64))

def request(name,tape):
    raw=data.copy()
    if name=='panic':
        bed=(IN/'panic.s16le').read_bytes()
        for k in range(SLOTS):
            struct.pack_into('<32i',raw,k*364+236,*struct.unpack_from('<128h',bed,k*256)[::4])
    view={}
    for e in tape:
        k=e['slot']
        j=k*364
        if 'midi' in e:
            n=raw[j+8]
            raw[j+8]=n+1
            struct.pack_into('<7I',raw,j+12+n*28,ops.index(e['op']),e['pc'],paths.index(e['path']),
                             e['gen'],e['serial'],int(e['midi'],16),e.get('due',0))
            if e['op']=='queue':
                view[e['due']]=[dict(e,slot=e['due'],op='arrive')]
        else:
            raw[j+4]=edits.index(e['op'])
            if e['op']=='panic':
                for future in [n for n in view if n>k]:
                    del view[future]
        view.setdefault(k,[]).append(e)
    return raw,view

def execute(name, raw):
    cmd=[OUT/('sanitized' if name=='new' and 'sanitized' in sys.argv else name)]
    if name=='new':
        cmd.append('--trace')
    results=subprocess.check_output(cmd,input=raw)
    assert len(results)==SLOTS*(784 if name=='old' else 1956)
    js=subprocess.check_output(['node','wasm.cjs',name],input=raw)
    if results!=js:
        index=next(i for i,(a,b) in enumerate(zip(results,js,strict=True)) if a!=b)
        raise AssertionError((name,index,'native/WASM byte'))
    return results

summary=[]
events=[]
commit=[]
windows=[]

def put(name,rows):
    with (RESULTS/(name+'.csv')).open('w') as f:
        out=csv.DictWriter(f,fieldnames=rows[0].keys(),lineterminator='\n')
        out.writeheader()
        out.writerows(rows)

def digest(data):
    return hashlib.sha256(data).hexdigest()

def extract(raw,width,word):
    return b''.join(struct.pack('<32h',*struct.unpack_from('<32i',raw,i*width+word*4))
                    for i in range(SLOTS))

def run(name,tape):
    raw,view=request(name,tape)
    old=execute('old',raw)
    new=execute('new',raw)
    before=lambda k:struct.unpack_from('<196i',old,k*784)
    after=lambda k:struct.unpack_from('<201i',new,k*1956)
    old_keys=extract(old,784,36)
    keys=extract(new,1956,36)
    old_mix=extract(old,784,164)
    mix=extract(new,1956,164)
    if name in golden:
        assert digest(old_keys)==golden[name]['keysSHA256']
        assert digest(old_mix)==golden[name]['mixSHA256']
    got=[]
    applied=[]
    peak=0
    gaps=0
    for k in range(SLOTS):
        a,b=before(k),after(k)
        assert a[:4]==b[:4] and a[12:18]==b[12:18],(name,k,'graph')
        assert b[15]==0 and max(b[198:200])<=4
        peak=max(peak,*b[198:200])
        # Every sample of backing at unity, same gain and selected return.
        if a[36:68]!=b[36:68]:
            assert tuple(x-y for x,y in zip(a[164:196],a[36:68]))==tuple(x-y for x,y in zip(b[164:196],b[36:68]))
        else:
            assert a[164:196]==b[164:196]
        drive=b[12]
        assert b[36:68]==(b[100:132] if drive==1 else b[132:164])
        assert not any(b[132:164] if drive==1 else b[100:132])
        assert b[68:100]==tuple(x*drive for x in b[36:68])
        if name in golden and name not in ('stuck','overtaken'):
            assert a==b[:196],(name,k,'original slot changed')
        if k in view or b[200] or k in (2254,7499):
            windows.append(dict(case=name,slot=k,frame=k*32,revision=b[0],pc1=paths[b[1]],
                                before=a[4],after=b[4],down=b[5],sustain=b[6],panic=b[7],
                                pending1=b[198],pending2=b[199],last1=b[196],last2=b[197],
                                keys1=b[18],keys2=b[19],oldFirst=a[36],first=b[36],
                                oldMix=a[164],mix=b[164],attacks=b[8],releases=b[9]))
        i=0
        for e in view.get(k,[]):
            if 'midi' in e:
                x,y=labels[a[20+i*2]],labels[b[20+i*2]]
                i+=1
            else:
                x=y={'reject':'rejected','panic':'silenced','resume':'resumed'}.get(e['op'],'changed')
            row=dict(case=name,slot=k,frame=k*32,op=e['op'],pc=e.get('pc',0),serial=e.get('serial',0),
                     path=e.get('path','-'),gen=e.get('gen',0),midi=e.get('midi','-'),
                     before=x,after=y,oldGates=a[4],gates=b[4],depth1=b[198],depth2=b[199])
            events.append(row)
            got.append(row)
        assert i==b[16],(name,k,i,b[16])
        for i in range(b[200]):
            pc,serial,gen,path,midi,res,gates,wait,skipped=struct.unpack_from('<9I',new,k*1956+804+i*36)
            row=dict(case=name,slot=k,frame=k*32,pc=pc,serial=serial,gen=gen,path=paths[path],
                     midi=f'{midi:06X}',result=labels[res],gates=gates,waitSlots=wait,
                     waitFrames=wait*32,skipped=skipped)
            assert wait<=16,(name,k,wait)
            commit.append(row)
            applied.append(row)
            gaps+=skipped
    if name in golden:
        expected=[(int(e['slot']),e['result']) for e in originals if e['case']==name]
        assert expected==[(e['slot'],e['before']) for e in got]
    def results(k):
        return [(e['pc'],e['serial'],e['result'],e['waitSlots']) for e in applied if e['slot']==k]
    def verdicts(k):
        return [e['after'] for e in got if e['slot']==k]
    if name=='overtaken':
        assert before(2253)[20]==6 and before(7499)[19]==1
        assert verdicts(2245)==['held'] and after(2245)[197]==2
        assert results(2253)==[(2,3,'release',0),(2,4,'pedal',8)]
        assert not after(2253)[4] and not any(after(2254)[36:68])
        assert after(7499)[9]==5 and not after(7499)[4]
        oracle=execute('old',request(name,ideal)[0])
        assert mix==extract(oracle,784,164) and keys==extract(oracle,784,36)
    if name in ('forward','reverse'):
        assert verdicts(2199)==['stale'] and verdicts(2200)==['duplicate','attack']
        assert results(2200)==[(2,3,'attack',0)] and results(2203)==[(2,4,'release',0)]
        assert results(2205)==[(1,3,'sustained',0),(1,4,'pedal',7)]
        assert after(2205)[4:7]==(2,2,0) and after(2205)[19]==128
        assert verdicts(2206)==['stale'] and not after(2223)[4]
        assert before(7499)[4]==1 and after(7499)[4]==0
    if name in ('deadline','expired','loss','burst'):
        assert results(2249)==[(1,4,'attack',0)]
    if name=='deadline':
        assert results(2261)==[(2,3,'release',0),(2,4,'pedal',16)]
        assert not gaps and not after(2261)[4]
    if name in ('expired','loss'):
        assert results(2261)==[(2,3,'gap',0),(2,4,'pedal',16)]
        assert gaps==1 and after(7499)[4]==2
        assert verdicts(2262)==(['expired'] if name=='expired' else [])
    if name=='burst':
        assert peak==4 and verdicts(2248)==['overflow'] and verdicts(2250)==['duplicate']
        assert [x[1] for x in results(2253)]==[3,4,5,6,7]
        assert results(2254)==[(2,8,'pedal',0)] and not after(2256)[4]
    if name=='unplug':
        assert results(2204)==[(1,4,'cancelled',2)] and after(2204)[4]==2
        assert verdicts(2213)==['stale'] and after(2213)[4]==3
        assert not after(2240)[4]
    if name=='clear':
        assert after(2204)[7] and not after(2204)[4] and not after(2204)[198]
        assert not any(after(2204)[164:196]) and not after(2205)[4]
        assert verdicts(2206)==verdicts(2214)==['stale'] and not results(2213)
        assert not after(2220)[4]
    if name=='stuck':
        assert gaps==1 and after(7499)[19]==1 and results(2417)[0][2]=='gap'
    maxwait=max((x['waitSlots'] for x in applied),default=0)
    summary.append(dict(case=name,slots=SLOTS,peak=peak,maxWait=maxwait,gaps=gaps,
                        beforeEnd=before(7499)[4],afterEnd=after(7499)[4],
                        changedSamples=sum(x!=y for x,y in zip(struct.iter_unpack('<h',old_keys),
                                                               struct.iter_unpack('<h',keys))),
                        oldKeysSHA256=digest(old_keys),keysSHA256=digest(keys),
                        oldMixSHA256=digest(old_mix),mixSHA256=digest(mix)))
    print(name,'peak',peak,'wait',maxwait,'gaps',gaps,'final owners',before(7499)[4],after(7499)[4], flush=True)

for name,tape in cases.items():
    run(name,tape)
put('events',events)
put('applied',commit)
put('windows',windows)
put('summary',summary)
print(len(cases),'trials matched WASM and native for both builds')
