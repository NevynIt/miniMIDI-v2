"""Convert the private take files to unsigned, relative MIDI timings only.
python3 -B r102/analyze.py [path/to/takes] [--header build/r102/timings.inc]
"""
import argparse,json,math
from pathlib import Path
here=Path(__file__).parent
saved=here/'results/timings.json'
def fields(s):
    return {k:int(v) if v.isdecimal() and k not in ('hash','txhash','lamps') else v
            for k,v in (word.split('=',1) for word in s.split() if '=' in word)}
def need(x,name):
    if not x: raise ValueError(name)
def convert(t):
    need(t['bars']==8 and t['pace']==1 and t['refresh'] in (0,12),'Wrong performance')
    a,dev,keys,load=[fields(t[k]) for k in ('host','device','keys','load')]
    need(a['rx']==dev['tx']==a['completed']==dev['completed']==a['ack']==dev['ack']==192,'Input count')
    need(a['keys']==112 and a['panel']==80 and keys['hits']=='8/8/8/8' and keys['knobs']==16,'Route')
    need(not any(keys[k] for k in ('down','held','pedal','pad','unknown')),'Missed release')
    need(not any(a[k] for k in ('drops','miss','busy','stale','rejected','other','paused','paint','badmark','audio_oe','sd_oe')),'Host fault')
    need(not any(dev[k] for k in ('wait','bad','partial','wrong','badmark','audio_oe','running','cut')),'Fixture fault')
    need(a['hash']==dev['txhash']=='ae615145','Incoming packet hash')
    need(a['lamps']==dev['hash'] and a['pictures']==dev['pictures'],'Paint hash')
    need(a['tx']==a['done']==192+int(dev['lamps'])==192+55*a['pictures'],'Outgoing count')
    need(abs(load['us']-1000*load['frames'])<=1000 and not (load['missed'] or load['fail'] or load['over']),'Clock')
    need(len(t['alpha'])==len(t['bravo'])==192,'Trace length')
    rows=[]
    for (arrival,queue,service),(tx,jitter,rtt,complete) in zip(t['alpha'],t['bravo']):
        rows.append([(tx-t['bravo'][0][0])%2**32,(arrival-t['alpha'][0][0])%2**32,
                     jitter,complete,service,queue,rtt])
    return dict(refresh=t['refresh'],pictures=a['pictures'],paintHash=a['lamps'],eventHash=a['hash'],
                load=load,events=rows)
def summary(x):
    y=sorted(x)
    return [y[math.ceil(q*len(y))-1] for q in (.5,.95,1)]
def validate(data):
    need([t['refresh'] for t in data]==[0,12,12,0,0,12],'Paired order')
    for t in data:
        rows=t['events']
        need(len(rows)==192 and t['eventHash']=='ae615145','Trace or hash')
        need((t['pictures']>0)==bool(t['refresh']),'Paint state')
        for i,(tx,arrival,jitter,complete,service,queue,rtt) in enumerate(rows):
            need(0<complete<=rtt and 0<=service<rtt and 0<=queue<rtt,'Time order')
            need(not i or (tx>rows[i-1][0] and arrival>=rows[i-1][1]),'Sequence')
            need(abs(tx-arrival)<3000 and 0<=jitter<=3000,'Clock or submission')
    for refresh in (0,12):
        group=[t for t in data if t['refresh']==refresh]
        rows=[r for t in group for r in t['events']]
        loads=[t['load'] for t in group]
        print('Repaint interval',refresh,'ms. Events',len(rows),'extra lights',sum(t['pictures']*55 for t in group))
        for i,name in enumerate(('scheduling','USB IN complete','host service','dispatch','lamp RTT'),2):
            print(name,'median/p95/max us',*summary(r[i] for r in rows))
        notes=[r for i,r in enumerate(rows) if i%24 in (3,4,5,16,20,22)]
        print(len(notes),'key attacks only, USB IN median/p95/max us',*summary(r[3] for r in notes))
        print('Key attacks only, lamp RTT median/p95/max us',*summary(r[6] for r in notes))
        print('PIO frame mean share %.3f%%'%(100*sum(l['irq'] for l in loads)/sum(l['us'] for l in loads)))
        print('Max frame, poll, gap between polls (us)',*(max(l[k] for l in loads) for k in ('max','poll','service')))
        print('HCD failures, missed ticks, cost over 1 ms',*(sum(l[k] for l in loads) for k in ('fail','missed','over')))
def export(data,out):
    with out.open('w') as f:
        print('// Derived from R102 relative MIDI measurements. Times in microseconds.',file=f)
        print('constexpr Take timings[]={',file=f)
        for t in data:
            load=t['load']
            print('{%d,%d,%d,%d,%d,{'%(t['refresh'],t['pictures'],load['irq'],load['us'],load['max']),file=f)
            for r in t['events']: print('{'+','.join(map(str,r))+'},',file=f)
            print('}},',file=f)
        print('};',file=f)
if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('folder',type=Path,nargs='?')
    cli.add_argument('--header',type=Path)
    opt=cli.parse_args()
    if opt.folder:
        data=[convert(json.loads(f.read_text())) for f in sorted(opt.folder.glob('take*.json'))]
    else: data=json.loads(saved.read_text())
    validate(data)
    if opt.folder:
        saved.write_text('[\n'+',\n'.join(json.dumps(t,separators=(',',':')).replace('],[','],\n[') for t in data)+'\n]\n')
    if opt.header: export(data,opt.header)
