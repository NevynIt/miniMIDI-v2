"""Reproduce the two-board comparison from numeric measurements, offline."""
import csv
import json
from pathlib import Path
from collections import defaultdict

root = Path(__file__).resolve().parent
import importlib.util
spec = importlib.util.spec_from_file_location('r138_report',root.parent/'r138/report.py')
api = importlib.util.module_from_spec(spec)
spec.loader.exec_module(api)
results=root/'results'

def write(name,rows):
    with (results/name).open('w',newline='') as f:
        out=csv.DictWriter(f,fieldnames=rows[0],lineterminator='\n')
        out.writeheader()
        out.writerows(rows)

def files():
    metrics=[]
    chart=[]
    for board,directory in [('sd',api.root/'results'),('usb',results)]:
        api.traces=directory
        rows=api.read(board)
        api.check(rows)
        print(board,len(rows),api.prefetch(rows),'deficit (B), pages with in-flight refill')
        if board=='sd':
            shapes=[api.workload(api.read(f)) for f in ('sd','save','verify')]
        for i,name in enumerate((board,'save','verify')):
            section=api.read(name)
            assert api.workload(section)==shapes[i]
            assert not any(x['error'] for x in section)
            if i:
                assert sum(x['bytes'] for x in section)==1573556
                print(board,name,sum(x['span_us'] for x in section),'us including generation/checks')
            groups=defaultdict(list)
            for x in section:
                groups[x['load'],x['kind'],x['op']].append(x)
            for (load,kind,op),batch in groups.items():
                stat=dict(source=board,load=load,kind=kind,op=op,**api.summarize(batch))
                metrics.append(stat)
                if board=='usb' and op in ['cold','warm','random','interleave']:
                    chart.append(dict(**stat,latencies=[r['us'] for r in batch]))
        paced=api.read('paced')
        assert sorted(t['pages'] for t in paced)==[2,2,8,8,8]
        for t in paced:
            if t['pages']==8:
                assert t['crc']=='5979a188' and t['refills']==768 and not t['missed'] and not t['underruns']
            else:
                assert t['underruns']>0
        print(board,'loaded',api.summarize([x for x in rows if x['load']]))
    write('summary.csv',metrics)
    return chart

def scores():
    lines=(results/'vectors.txt').read_text().splitlines()[1:]
    oracle={(i//25,int(a[1]),int(a[2]) if int(a[1])!=3 else 1):a
            for i,l in enumerate(lines) for a in [l.split()]}
    assert len(oracle)==150
    groups=defaultdict(list)
    for board in ('usb','sd'):
        for row in csv.DictReader((results/(board+'-scores.csv')).open()):
            t={k:int(v) if k not in ('crc','expected') else v for k,v in row.items()}
            v=oracle[t['patch'],t['mode'],t['n']]
            assert t['expected']==v[-1] and t['ms']==4000 and t['us']>=4000000
            assert t['pages'] in (8,64) and t['roll']==(5 if t['pages']==8 else 16)
            assert t['reads']<=4096 and t['p95']<=t['worst'] and t['p95']<65535
            complete=t['crc']==v[-1] and t['attacks']==int(v[3]) and t['peak']==int(v[4])
            clean=complete and t['level'] and t['us']<=4001500 and not any(t[k] for k in
                'held active steals drop clip starve missing late zero'.split())
            assert int(clean)==t['clean']
            groups[board,t.get('mixed',0),t['mode'],t['pages'],t['patch'],t['n']].append(t)
    # At every voice boundary require the last clean and first failing
    # chord to be repeated. Exclude the separate mixed takes and split sweep.
    for prefix in {k[:5] for k in groups if not k[1] and k[2]!=3}:
        counts={k[-1]:v for k,v in groups.items() if k[:5]==prefix}
        assert sorted(counts)==list(range(1,max(counts)+1))
        failure=next((n for n in sorted(counts) if not all(t['clean'] for t in counts[n])),9)
        assert failure==1 or len(counts[failure-1])>=3
        assert failure==9 or len(counts[failure])>=3
    with (results/'hub.csv').open() as f:
        hub=list(csv.DictReader(f))
    assert len(hub)==sum(len(v) for k,v in groups.items() if k[1])
    for row in hub:
        assert row['events']==row['ack']=='192'
        assert row['wrong']==row['partial']==row['bad']=='0'
        assert int(row['lamps'])==55*int(row['panels'])
    summary=[]
    for (board,mixed,mode,pages,patch,n),batch in sorted(groups.items()):
        s=dict(board=board,mixed=mixed,mode=mode,pages=pages,patch=patch,n=n,
               passes=sum(t['clean'] for t in batch),runs=len(batch),expected=batch[0]['expected'])
        for k in 'peak files cursors preload bytes p95 worst render schedule max io stack worker starve late steals drop clip held active'.split():
            s[k]=max(t[k] for t in batch)
        summary.append(s)
    write('scores.csv',summary)
    return summary

if __name__=='__main__':
    files()
    if (results/'usb-scores.csv').exists():
        for s in scores():
            if s['mode']==0 and s['runs']>=3:
                print(*(s[k] for k in ('board','mixed','pages','patch','n','passes','runs')))
