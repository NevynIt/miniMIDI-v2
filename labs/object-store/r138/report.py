"""Reproduce the numeric report. No devices, external dependencies or user data."""
import csv
import json
import math
from collections import defaultdict
from pathlib import Path
from statistics import median
import sys

root=Path(__file__).parent
traces=root/'results'
def read(file):
    with open(traces/(file+'.csv')) as f:
        return [{k:int(v) if k not in ('op','crc') else v for k,v in row.items()} for row in csv.DictReader(f)]

def workload(rows):
    return [(x['rep'],x['load'],x['kind'],x['step'],x['op'],x['offset'],x['requested'],x['bytes']) for x in rows]

def check(rows):
    assert not any(x['error'] or x['driver_us']>x['us'] or x['us']>x['span_us'] for x in rows)
    for rep in (1,2):
        for load in (0,1):
            for k in range(6):
                batch=[x for x in rows if (x['rep'],x['load'],x['kind'])==(rep,load,k)]
                assert [x['step'] for x in batch]==list(range((16,261,261,69,67,137)[k]))
                if k==0:
                    assert [(x['offset'],x['requested'],x['bytes']) for x in batch if x['requested']]==[
                        (0,1,1),(509,2048,2048),(1573369,512,7),(1573376,512,0)]
                    continue
                size=(0,512,2048,8192,2048,2048)[k]
                ops=[x for x in batch if x['requested']]
                assert all(x['requested']==x['bytes']==size for x in ops)
                if k<4:
                    expected=[512+i*size for i in range(32 if k==3 else 128)]*2
                elif k==4:
                    state=0x138140
                    expected=[]
                    for _ in range(64):
                        state^=(state<<13)&0xffffffff
                        state^=state>>17
                        state^=(state<<5)&0xffffffff
                        expected.append(512+512*(state%3069))
                else:
                    expected=[512+(i%4)*384*1024+(i//4)*2048 for i in range(128)]
                assert [x['offset'] for x in ops]==expected

def summarize(batch):
    us=sorted(x['us'] for x in batch)
    def total(k):return sum(x[k] for x in batch)
    def high(k):return max(x[k] for x in batch)
    return dict(n=len(batch),bytes=total('bytes'),us=sum(us),median_us=median(us),p95_us=us[math.ceil(.95*len(us))-1],
        max_us=us[-1],bps=round(1e6*total('bytes')/sum(us)),span_bps=round(1e6*total('bytes')/total('span_us')),
        driver_us=total('driver_us'),other_us=total('us')-total('driver_us'),gap_us=high('gap_us'),
        blocks=total('blocks'),missed=total('missed'),errors=total('error'))

def prefetch(rows):
    # Fluid stereo stream with an initially full ring and one outstanding
    # refill. Release a page slot before starting its read. Units of 1e-6 B.
    worst=0
    for load in (0,1):
        for rep in (1,2):
            for op in ('cold','warm'):
                deficit=0
                for x in rows:
                    if (x['load'],x['rep'],x['kind'],x['op'])!=(load,rep,2,op):continue
                    deficit=max(deficit-2048*1000000,0)+x['span_us']*288000
                    worst=max(worst,deficit)
    return math.ceil(worst/1e6),1+math.ceil(worst/2048e6)

def main(out):
    out.mkdir(exist_ok=True,parents=True)
    records={n:read(n) for n in ('baseline','sd','save','verify')}
    for n in ('sd','baseline'):
        a=records[n]
        check(a)
        print(n,'prefetch bytes + one page, total pages',*prefetch(a))
        for mode in (0,1):
            b=[r for r in a if r['load']==mode]
            print(n,'loaded' if mode else 'idle',summarize(b))
    assert workload(records['baseline'])==workload(records['sd'])
    for n in ('save','verify'):
        t=records[n]
        assert all(not x['error'] for x in t)
        assert sum(x['bytes'] for x in t)==1573376+180
        print(n,'including generation or comparison through close',sum(x['span_us'] for x in t),'us')
    outrows=[]
    for src,all_rows in records.items():
        by_group=defaultdict(list)
        for x in all_rows:
            by_group[x['load'],x['kind'],x['op']].append(x)
        for (loaded,k,op),batch in by_group.items():
            row=dict(source=src,load=loaded,kind=k,op=op,**summarize(batch))
            outrows.append(row)
    with (out/'summary.csv').open('w') as f:
        writer=csv.DictWriter(f,fieldnames=outrows[0].keys(),lineterminator='\n')
        writer.writeheader()
        writer.writerows(outrows)
    pace=read('paced')
    assert [r['crc'] for r in pace if r['pages']==8]==['5979a188']*3
    assert all(r['refills']==768 and not r['missed'] and not r['underruns'] for r in pace if r['pages']==8)
    assert all(r['underruns'] for r in pace if r['pages']==2)
    assert len(pace)==5
    web=[]
    for row in outrows:
        if row['source']!='sd' or row['op'] not in ('cold','warm','random','interleave'):continue
        samples=[x for x in records['sd'] if (x['kind'],x['op'],x['load'])==(row['kind'],row['op'],row['load'])]
        web.append(dict(**row,latencies=[r['us'] for r in samples]))
    (out/'readings.json').write_text(json.dumps(web,separators=(',',':')))

if __name__=='__main__':main(Path(sys.argv[1]))
