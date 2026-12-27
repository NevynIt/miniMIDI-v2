"""Offline R275 trace checks and planning summary."""
import json, hashlib
from pathlib import Path
from collect import make
from replay import emulate

def summary(records):
    assert len(records)==8
    groups=[]
    for n,r in enumerate(records):
        assert r['bank']==4+n%4 and r['peer']==bool(n//4)
        info=r['info']
        assert len(info)==16 and info[4:6]==[128,0]
        assert info[0]==0x2007f000+3424 and info[2]==0x2007f000+3472+4*(n%4)
        assert bool(info[7])==r['peer'] and info[7]<=info[1]
        assert r['depth']<=448 and 0<r['elapsedNs']<100000000
        assert len(r['rows'])==len(r['span'])==8
        for i,(job,span) in enumerate(zip(r['rows'],r['span'])):
            assert len(job)==len(span)==32 and all(0<a<=b<=65535 for a,b in zip(job,span))
            assert 0<=info[8+i]<=32*(i%2)
            groups.append(dict(peer=r['peer'],bank=r['bank'],mode=i,irqPending=info[8+i],
                  pbMin=min(job),pbMax=max(job),spanMin=min(span),spanMax=max(span),
                  misses=sum(x>96000 for x in span)))
    return groups

if __name__=='__main__':
    data,_,_=make()
    emulate(2)
    print('Base scratch before placement parameters',hashlib.sha256(data).hexdigest())
    records=[json.loads(p.read_text()) for p in sorted(Path('.').glob('m??.json'))]
    rows=summary(records)
    for field in ('pb','span'):
        peak=max(rows,key=lambda x:x[field+'Max'])
        jitter=max(rows,key=lambda x:x[field+'Max']-x[field+'Min'])
        print(field,peak,'max within-cell spread',jitter[field+'Max']-jitter[field+'Min'],jitter)
    print('host ns',min(r['elapsedNs'] for r in records),max(r['elapsedNs'] for r in records))
    print('IRQ outstanding',sum(x['irqPending'] for x in rows),'misses',sum(x['misses'] for x in rows))
    for sample in ['info','span']:
        import copy
        bad=copy.deepcopy(records)
        if sample=='info':bad[0]['info'][5]=1
        else:bad[0]['span'][0][0]=0
        try:summary(bad)
        except AssertionError:continue
        raise AssertionError('bad trace accepted')
    result=dict(schema='miniMIDI.interference/1',target='R110 Alpha M33',hz=144000000,
                frames=32,rate=48000,strict=False,case=20,rows=rows,
                provisionalCycles=dict(pb=2560,throughCompletion=22000))
    print('PASS malformed traces rejected')
    Path('build/profile.json').write_text(json.dumps(result,indent=2)+'\n')
