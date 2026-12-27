"""One independent process per fault case. Only serialized copies enter receivers."""
import ctypes as C
from hashlib import sha256
import json, os, struct, sys
from pathlib import Path
from adapter import Worker
from controller import Controller

base = Path(os.environ['BASE'])
target = int(sys.argv[1])
assert target in range(4)
plan = json.loads((base/'R254/plans.json').read_text())
epoch = plan['epoch']
assert epoch == 7
nodes = {n['slot']: Worker(n['uid'],base/'R234/out'/n['image']) for n in plan['nodes']}
lib = C.CDLL('./build/gate.so')
lib.enroll.restype = C.c_uint32
log = []
def record(slot,op,detail):
    if op != 'block':
        log.append([slot,op,detail])
ctl = Controller(lib,nodes,record)
assert ctl.deploy(epoch)==[1,2,3]
assert len({id(w.cpu) for w in nodes.values()})==3
peers = [k for k in nodes if k!=target]
def snapshot():
    return [(nodes[k].digest(),nodes[k].swd,ctl.gen[k],ctl.next[k]) for k in peers]

pcm = C.c_int16*32
wire = C.c_ubyte*1024
source = struct.unpack('<6144h',Path('build/source.raw').read_bytes())
original = [list(map(int,line.split(',')[12:])) for line in
            (base/'R282/build/native.csv').read_text().splitlines()[96:192]]
for i in range(5):
    lib.init_lane(i)
    lib.restart(i,0)
expected = {}
events = {}
pending = {}
traces = []
local_audio,remote_audio = bytearray(),bytearray()
streams = [bytearray() for _ in range(5)]
zeros = (0,)*32
# Independent sender clocks. Service phases 0,1,2 mean the same timeline
# tag can be produced up to two receiver periods apart.
phase = [0,1,2,0,0]
def emit(i,b):
    slot = i+1
    fresh = b==0
    if slot==target:
        if b==32:
            saved=snapshot()
            old=ctl.gen[slot]
            nodes[slot].fail='verify'
            assert not ctl.prepare(slot) and not ctl.gen[slot]
            assert snapshot()==saved
            assert ctl.block(slot,old,epoch,b*32,144) is None
            emit.old=old
        if 32<=b<36:
            return
        if b==36:
            saved=snapshot()
            assert ctl.prepare(slot)
            assert not ctl.start(slot,epoch,b*32+1)
            assert ctl.start(slot,epoch,b*32)
            assert ctl.gen[slot]!=emit.old and snapshot()==saved
            assert ctl.block(slot,emit.old,epoch,b*32,144) is None
            lib.restart(i,b*32)
            fresh=True
    # Change transpose before release. R225 must release the original C.
    status=0
    if i<3:
        if fresh or b in (16+i,48+i,72+i):status=144
        if b in (2,25+i,41,60+i,92+i):status=128
        if b==41 and slot!=target:status=0
    event=lib.advance(i,b*32,status)
    assert event==status
    if i<3:
        generation=ctl.gen[slot]
        before=nodes[slot].swd
        samples=ctl.block(slot,generation,epoch,b*32,event)
        assert before==nodes[slot].swd
        ref=pcm()
        assert lib.reference(i,b*32,event,ref,int(fresh))
        local=tuple(ref)
    else:
        generation=1
        samples=source[64*b+i-3:64*(b+1):2]
        local=tuple(original[b][i-3::2])
    assert samples==local
    packet=wire()
    lib.encode_lane(i,generation,pcm(*samples),packet)
    # Copy exactly one lane. No pointer, host state or work queue crosses.
    delay=phase[i] if i<3 else (b+i)%3
    pending.setdefault(b+delay,[]).append((i,b,bytes(packet)))
    events[i,b]=(generation,event)
    expected[i,b]=local

for t in range(98):
    for i in range(5):
        lib.begin(i,t*32)
        b=t-phase[i]
        if 0<=b<96:emit(i,b)
    for i,b,data in reversed(pending.pop(t,[])):
        if t==0 and i==0:
            assert lib.receive(1,wire.from_buffer_copy(data))==1
        assert lib.receive(i,wire.from_buffer_copy(data))==0
        assert lib.receive(i,wire.from_buffer_copy(data))==4
        if i==0 and b==0:old_packet=data
    src=t-2
    remote,local,levels,gens,notes=[],[],[],[],[]
    for i in range(5):
        gen,event=events.get((i,src),(0,0))
        got=pcm()
        assert lib.consume(i,max(src,0)*32,gen,event,got)==bool(gen)
        ref=expected.get((i,src),zeros)
        assert tuple(got)==ref
        remote.extend(got)
        local.extend(ref)
        streams[i].extend(bytes(got))
        levels.append(max(map(abs,got)))
        gens.append(gen)
        notes.append(event)
    if t==2:assert lib.receive(0,wire.from_buffer_copy(old_packet))==2
    for data,out in [(local,local_audio),(remote,remote_audio)]:
        buf=(C.c_int16*64)()
        lib.mix(t*32,(C.c_int16*160)(*data),buf)
        out.extend(struct.pack('<64h',*(s for pair in zip(buf[:32],buf[32:]) for s in pair)))
    traces.append(dict(source=src,peaks=levels,tickets=gens[:3],notes=notes[:3],
                       clocks=[ctl.next[k]//32 for k in nodes],swd=[w.swd for w in nodes.values()]))
assert not pending and local_audio==remote_audio and any(remote_audio)
assert all(ctl.next[k]==3072 for k in nodes)
assert sum(not g for r in traces[2:] for g in r['tickets'])==(4 if target else 0)
def digest(data):return sha256(data).hexdigest()
result=dict(target=target,lead=2,log=log,trace=traces,mix=digest(remote_audio),lanes=list(map(digest,streams)))
if target:
    healthy=json.loads(Path('build/0.json').read_text())
    for i in range(5):
        if i+1!=target:assert result['lanes'][i]==healthy['lanes'][i]
    for slot in peers:
        assert all(r['clocks'][slot-1]==s['clocks'][slot-1] and r['swd'][slot-1]==s['swd'][slot-1]
                   for r,s in zip(traces,healthy['trace']))
    assert result['mix']!=healthy['mix']
Path(f'build/{target}.json').write_text(json.dumps(result,separators=(',',':'))+'\n')
Path(f'build/{target}.pcm').write_bytes(remote_audio)
print('reload',target,'local = remote',result['mix'],'SWD counts',traces[-1]['swd'])
