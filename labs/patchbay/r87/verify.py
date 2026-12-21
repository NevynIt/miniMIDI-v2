"""Drive one offline native/WASM pair. Check packets against the score, not against each other."""
import csv
import hashlib
import json
from pathlib import Path
import struct
import subprocess as sp
import sys
from collections import Counter
import scores

out = Path('../build-r87')
results = out / 'results'
results.mkdir(exist_ok=True)
layout = '''words frame width preset online muted panic received rejected held sustained voices owners
stage stageHeld stagePedals peers live wanted streams pool revision drops overloads echoes duplicates
missedCleanup peak rendered stageCable stageChannels messages'''.split()
targets = ['A', 'B', 'stage', 'local']
reasons = ['music', 'unplug', 'rejoin', 'panic']
cases = scores.build()
plan = dict(revision='first-keys-1', hz=48000, fields=layout, cases=cases)
(out / 'replay.json').write_text(json.dumps(plan, separators=(',', ':')) + '\n')
sha = lambda b: hashlib.sha256(b).hexdigest()
original = {file: digest for digest, file in
            (line.split() for line in (scores.reference / 'pcm.sha256').read_text().splitlines())}


def inputs(case, width):
    blocks = {}
    for f, op, arg in case['actions']:
        assert f % width == 0 and f not in blocks
        blocks[f] = [op, arg, width, 0]
    for f, s, status, a, b in case['midi']:
        block = blocks.setdefault(f - f%width, [0,0,width,0])
        block[3] += 1
        block.extend([s,f%width,status,a,b])
    # Deliberately allow an unaligned final block.
    for f in range(0, case['frames'], width):
        b = blocks.get(f, [0,0,width,0])
        b[2] = min(width, case['frames'] - f)
        yield b


def logical(s):
    return 0 if s==0 else 1 if s<=4 else 2


def check_run(name, case, width, chunks):
    global block_count
    online = 0
    is_panic = False
    preset = case['actions'][0][2] & 255
    gate = preset == 4
    expected = {1:[4,8], 2:[4,4], 3:[], 4:[12,12]}.get(preset, [14,13,13,13,13,11,11])
    routes = expected+[0]*(7-len(expected))
    wanted = sum(mask << (s*4) for s,mask in enumerate(routes))
    x_cable = int(preset == 1)
    pcm, trace, windows = bytearray(), [], {}
    attacks, counts = Counter(), Counter()
    for b in inputs(case, width):
        h, samples, records = next(chunks)
        block_count += 1
        op, val, length, n = b[:4]
        f = len(pcm)//2
        assert h['frame']==f and h['width']==length and h['preset']==preset
        if op==1: online = 7 if val & 256 else 0
        if op==2: online |= 1<<val
        if op==3: online &= ~(1<<val)
        if op==4: gate = bool(val)
        if op==5: is_panic = True
        if op==6: is_panic = False
        active = [mask & (8|online) if online & (1<<logical(s)) else 0 for s,mask in enumerate(routes)]
        live = sum(mask << (s*4) for s,mask in enumerate(active))
        assert (h['online'],h['muted'],h['panic'],h['stageCable']) == (online,gate,is_panic,x_cable)
        assert h['live']==live and h['wanted']==wanted, (name,h,live,wanted)
        assert not any(h[k] for k in ('echoes','duplicates','drops','overloads'))
        assert h['pool']==h['streams']*256
        # The monitor must be at digital zero through every silent block.
        assert max(map(abs,samples))==h['peak']<=32767
        assert not (gate or is_panic) or not any(samples)
        assert sum(bool(v) for v in samples)==h['rendered']
        pcm.extend(struct.pack('<'+'h'*length, *samples))
        music = Counter()
        admitted = 0
        for i in range(n):
            src,offset,status,key,value = b[4+i*5:9+i*5]
            if src>=128 or not routes[src] or not (online >> logical(src))&1: continue
            admitted += 1
            if is_panic: continue
            for d in range(4):
                if not active[src] & (1<<d): continue
                cable = src - [0,1,5][logical(src)] if d==3 else x_cable if d==2 else 0
                music[(d,src,offset,status,key,value,cable)] += 1
        assert (h['received'], h['rejected']) == (admitted, n-admitted)
        assert Counter(r[:-1] for r in records if r[-1]==0)==music, (name, f, music,records)
        for dest,s,off,status,a,b2,cable,why in records:
            assert dest!=logical(s)
            if why:
                assert status>>4==8 or (status>>4==11 and a==64 and b2==0)
                assert op==[0,3,2,5][why] and dest<3
            if status>>4==9 and b2:
                attacks[dest]+=1
            trace.append(dict(case=name, frame=f+off, source=s, dest=targets[dest], cable=cable,
                              status=status, a=a, b=b2, reason=reasons[why]))
        for field in ('rejected','echoes','duplicates','missedCleanup','rendered'):
            counts[field] += h[field]
        for field in ('peak','streams','stage','held','voices'):
            counts[field] = max(counts[field],h[field])
        if n or op or records or f+length==case['frames']:
            windows[f] = dict(case=name,op=op,value=val,**{k:v for k,v in h.items() if k!='words'})
    stuck = h['held'] + h['sustained'] + h['peers'] + h['stage']
    assert stuck==int(name=='lost-cleanup') and h['voices']==0, (name,h)
    assert h['stagePedals']==(32768 if name=='lost-cleanup' else 0)
    if name.startswith('r64-'):
        assert sha(pcm)==original['shared-'+name[4:]+'.s16le'], (name,sha(pcm))
    row = dict(case=name,frames=len(pcm)//2,localOn=attacks[3],stageOn=attacks[2],peerOn=attacks[0]+attacks[1],
               cleanup=sum(e['reason']!='music' for e in trace), stuck=stuck, **counts, pcmSHA256=sha(pcm))
    return dict(pcm=pcm,row=row,trace=trace,windows=windows)


def packets(data):
    pos = 0
    while pos < len(data):
        h = dict(zip(layout,struct.unpack_from('<32I',data,pos)))
        assert h['words']==96+8*h['messages']
        samples = struct.unpack_from('<'+'i'*h['width'],data,pos+128)
        records = [struct.unpack_from('<8I',data,pos+384+32*i) for i in range(h['messages'])]
        yield h, samples, records
        pos += h['words']*4
    assert pos==len(data)


def replay(width):
    raw = b''.join(struct.pack('<'+'I'*len(b), *b) for case in cases.values() for b in inputs(case,width))
    native = sp.check_output([out / (sys.argv[1] if len(sys.argv)>1 else 'native')],input=raw)
    wasm = sp.check_output(['node','wasm.cjs'],input=raw)
    assert native==wasm
    chunks = packets(native)
    runs = {name:check_run(name,case,width,chunks) for name,case in cases.items()}
    assert next(chunks,None) is None
    return runs

block_count = 0
runs = replay(32)
wide = replay(64)
for name,run in runs.items():
    assert run['pcm']==wide[name]['pcm'], name
    # Sinks drain independently. Preserve each destination's original order.
    by_dest = lambda rows: sorted(rows, key=lambda e:e['dest'])
    assert by_dest(run['trace'])==by_dest(wide[name]['trace']), name
print(len(cases),'scores,',block_count,'blocks, native = WASM, 32 = 64, all seven R64 digests matched')

def at(name, frame, *keys):
    h = runs[name]['windows'][frame]
    return tuple(h[k] for k in keys)

# There is one held C at a powered receiver while the cable is physically absent.
assert at('rejoin',2816,'stage','stageHeld','stagePedals')==(1,1,32768)
assert at('rejoin',5632,'stage','stagePedals')==(0,0)
assert at('lost-cleanup',5632,'stage','stagePedals','missedCleanup')==(1,32768,2)
assert runs['rejoin']['pcm']==runs['lost-cleanup']['pcm']
assert [(e['frame'],e['status'],e['a'],e['b']) for e in runs['rejoin']['trace']
        if e['reason']=='rejoin']==[(5632,143,60,0),(5632,191,64,0)]
assert at('fresh',256,'stageChannels')==((1<<15)|4,)
assert at('player-gone',512,'owners','sustained','stage')==(3,1,2)
assert at('player-gone',1024,'owners','sustained','stage')==(2,0,1)
assert at('player-gone',1984,'owners','rejected')==(3,1)
assert at('unison',1024,'owners','stage')==(2,1)
assert at('shared-pedal',512,'owners','stage','stageHeld')==(1,2,0)
assert at('shared-pedal',1536,'owners','stage')==(0,0)
assert at('panic',768,'panic','stage','voices')==(1,0,0)
assert at('panic',1024,'panic','stage','voices')==(0,0,0)
assert at('join-held',384,'held','stage','messages')==(1,0,0)
assert at('pending-split',192,'held','stage','messages')==(0,0,0)
for name in ['empty','empty-replug']:
    assert not runs[name]['trace'] and not any(runs[name]['pcm']) and not runs[name]['row']['streams']
for name in ['external','muted-boot']:
    assert runs[name]['row']['stageOn'] == 2 and not any(runs[name]['pcm'])
assert runs['muted-boot']['row']['localOn']==2 and runs['external']['row']['localOn']==0
for left, right in [('keys-first','stage-first'),('fresh','invalid')]:
    assert runs[left]['pcm']==runs[right]['pcm'] and [
        list(e.values())[1:] for e in runs[left]['trace']]==[list(e.values())[1:] for e in runs[right]['trace']]
dry = runs['no-gate']['pcm']
assert runs['gate']['pcm']==dry[:1280]+bytes(1664)+dry[2944:4096]+bytes(3840)+dry[7936:]
assert at('gate',1472,'sustained','stage','messages')==(1,1,0)
assert runs['gate']['row']['stageOn']==2
assert runs['channels']['row']['stageOn']==16
assert runs['all-cables']['row']['localOn']==7
assert runs['all-cables']['row']['stageOn']==5

def table(name, rows):
    with (results / (name+'.csv')).open('w') as stream:
        writer=csv.DictWriter(stream,fieldnames=rows[0].keys(),lineterminator='\n')
        writer.writeheader()
        writer.writerows(rows)

table('summary',[r['row'] for r in runs.values()])
table('trace',[e for r in runs.values() for e in r['trace']])
table('windows',[e for r in runs.values() for e in r['windows'].values()])
print(sum(len(r['trace']) for r in runs.values()),'deliveries at each width, including',
      sum(r['row']['cleanup'] for r in runs.values()),'explicit cleanup messages')
