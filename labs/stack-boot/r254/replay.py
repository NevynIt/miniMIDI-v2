import os,json,ctypes,sys
from pathlib import Path
from adapter import Worker
from controller import Controller
root=Path(os.environ['BASE'])
target=int(sys.argv[1])
fault=sys.argv[2]
ids=ctypes.CDLL('./build/owner.so')
ids.enroll.restype=ctypes.c_uint32
plan=json.loads(Path("plans.json").read_text())
assert all(n["first"]==0 for n in plan["nodes"])
epoch=plan["epoch"]
rejoin=next(n["rejoin"] for n in plan["nodes"] if n["slot"]==target)
nodes={p['slot']:Worker(p['uid'],root/'R234/out'/p['image']) for p in plan['nodes']}
gold=list(map(int,(root/'R213/r213/golden.txt').read_text().split()))
rows=[]
def record(slot,op,detail):
    rows.append(dict(slot=slot,op=op,detail=detail,state=list(c.state.values()),
                     generations=list(c.gen.values()),swd=[w.swd for w in nodes.values()]))
c=Controller(ids,nodes,record)
others=[i for i in nodes if i!=target]
def play(slots,frame,first=0):
    before=[n.swd for n in nodes.values()]
    for i in slots:
        j=frame-first
        result=c.block(i,c.gen[i],epoch,frame,{0:144,64:128}.get(j,0))
        assert list(result)==gold[j:j+32]
    assert before==[n.swd for n in nodes.values()]
def snapshot():
    return [(nodes[i].digest(),nodes[i].swd,c.gen[i],c.next[i]) for i in others]
if fault=='cold':
    nodes[target].fail='verify'
    assert c.deploy(epoch)==others
    assert not c.gen[target] and c.state[target]=='invalid'
    play(others,0)
else:
    assert c.deploy(epoch)==[1,2,3]
    play(nodes,0)
    old=c.gen[target]
    saved=snapshot()
    nodes[target].fail=fault
    if fault=='start':
        assert c.prepare(target) and not c.start(target,epoch,32)
    else:
        assert not c.prepare(target)
    assert c.state[target]=='invalid' and not ids.current(target,old)
    assert not c.start(target,epoch,32) and c.block(target,old,epoch,32,0) is None
    assert snapshot()==saved
    record(target,'isolated','Peer RAM unchanged · old ticket refused')
play(others,32)
play(others,64)
saved=snapshot()
assert c.prepare(target)
assert not c.start(target,epoch-1,rejoin) and not c.start(target,epoch,rejoin+1)
assert c.start(target,epoch,rejoin)
assert snapshot()==saved
if fault!='cold':assert c.gen[target]!=old and c.block(target,old,epoch,96,144) is None
play(others,96)
play([target],rejoin,rejoin)
record(target,'rejoined','Same epoch · next boundary · zero runtime SWD calls')
print(json.dumps(rows,separators=(',',':')))
