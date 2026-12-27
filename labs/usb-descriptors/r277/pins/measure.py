"""Reduce anonymous R102 timings and R112 board counters, never audio samples."""
from pathlib import Path
import math, json, csv, sys, gzip, io
root=Path(__file__).resolve().parents[1]
src=root/'build/r112'
target=root/'r112/results'
target.mkdir(exist_ok=True)
def fields(line):
    return {k:int(v) if v.isdigit() and k not in ('hash','crc','lamps') else v
            for k,v in (w.split('=',1) for w in line.split() if '=' in w)}
def dist(data):
    v=sorted(data)
    if not v:return 0,0
    return v[math.ceil(.95*len(v))-1],max(v)
def result(variant,d):
    get=lambda k:fields(d.get(k,''))
    h,b,k,l,q,i,s=map(get,['host','device','keys','load','read','iso','score'])
    label=d['test'].split('.')[0]
    n=d['bars']*24
    lamps=int(b['lamps'])
    assert h['rx']==h['ack']==h['completed']==b['completed']==b['tx']==b['ack']==n
    assert h['hash']==b['txhash'] and b['hash']==h['lamps']
    assert lamps==55*h['pictures']==55*b['pictures'] and lamps+n==h['tx']==h['done']
    for keys,data in [('audio_oe sd_oe miss badmark drops stale rejected other',h),
                      ('wrong bad partial cut running audio_oe badmark',b),
                      ('held down pad pedal unknown',k),('fail over',l)]:
        assert not any(data[key] for key in keys.split()),(label,keys,data)
    alpha=d.get('alpha',[])
    bravo=d.get('bravo',[])
    assert len(alpha)==len(bravo)==n
    # Note-on on cable 0, taken from r102/phrase.hpp. No mixing of board clocks.
    notes=[r[3] for j,r in enumerate(bravo) if j%24 in (3,4,5,16,20,22)]
    p95,worst=dist(notes)
    ins,imax=dist(r[3] for r in bravo)
    rt,rmax=dist(r[2] for r in bravo)
    dispatch,amax=dist(r[1]+r[2] for r in alpha)
    if n:assert rmax==b['max'] and min(r[2] for r in bravo)>0
    if i:
        assert i['frames']==i['sof']>0 and not any(i[x] for x in ('dma','bad','alt','misses','closefail','expired'))
        if d['mode']&1: assert i['frames']==i['tx']==i['music']+i['z']
        if d['mode']&2: assert i['frames']==i['rx'] and i['last']<=10
        assert abs(i['elapsed']-1000*(i['frames']-1))<100
    failed=label in ('show','showagain')
    if s and not failed:
        assert s['crc']=='cdca5ba3' and s['bars']=='4f8af372/8bc647ed/35aad5d5/157fa99e/dac74c78/8b32d1e7/6445e54f/831ce6b8'
        assert s['on']==s['off']==4 and s['asked']==s['got']==1 and not (s['faults']+s['gates']+s['voices']+s['drops'])
        assert s['n']==i['music']==16000 and i['hash']=='f4ced78e' and i['l']==713467 and i['r']==707856
        assert not i['under'] and s['peak']==110
    if failed:assert i['music']==2067 and i['under']==1 and s['bars'].startswith('4f8af372/')
    if q:
        assert q['bytes']==q['matched']==q['size']*q['reads']>0 and not(q['bad']+q['errors']+q['lost']+q['busy'])
    if label=='backoff':assert get('drained')['bytes']==q['bytes'] and get('afterSuspend')['music']<5500
    mhz=120 if variant=='base' and label not in ('show144','read144','inMidi','stickMidi') else 144
    row=dict(stack=variant,mhz=mhz,take=label,mode=d['mode'],events=n,speed=d['speed'],lamp_ms=d['paint'],
             lamps=lamps,note95=p95,noteMax=worst,event95=ins,eventMax=imax,return95=rt,returnMax=rmax,
             dispatch95=dispatch,dispatchMax=amax,framePct=round(l['irq']*100/l['us'],2),
             isoDelta=i['elapsed']-1000*(i['frames']-1) if i else 0,
             renderPct=round(s['compute']/(s['n']*10),2) if s else 0)
    for name,obj,keys in [('core0',l,'us frames max gap service missed fail over'),
                          ('usb',i,'frames gap misses tx rx bytes empty last small big bad music z hash under dma'),
                          ('rd',q,'size scattered ranges reads bytes matched span total min p95lt_ms max bad errors'),
                          ('core1',s,'n max over crc peak got turn on off gates voices')]:
        for key in keys.split(): row[name+'_'+key]=obj.get(key,'')
    return row
def main():
    archive=target/'counters.json.gz'
    if sys.argv[1:]==['--collect']:
        takes=[]
        for mode in ('base','off','on'):
            for p in sorted((src/mode/'takes').glob('*.json')):
                d=json.loads(p.read_text())
                # Retain relative times for this synthetic phrase on each board separately.
                for side in ('alpha','bravo'):
                    if d.get(side):
                        origin=d[side][0][0]
                        for item in d[side]:item[0]=(item[0]-origin)%2**32
                takes.append([mode,d])
        assert len(takes)==38
        data=json.dumps(takes,separators=(',',':')).encode()
        archive.write_bytes(gzip.compress(data,mtime=0))
    else:assert not sys.argv[1:]
    takes=json.loads(gzip.decompress(archive.read_bytes()))
    rows=[result(mode,d) for mode,d in takes]
    assert len(rows)==38 and sum(r['events'] for r in rows)==7104
    buf=io.StringIO()
    writer=csv.DictWriter(buf,fieldnames=rows[0].keys(),lineterminator='\n')
    writer.writeheader()
    writer.writerows(rows)
    if sys.argv[1:]: (target/'runs.csv').write_text(buf.getvalue())
    else:assert buf.getvalue()==(target/'runs.csv').read_text()
    print(len(rows),'takes',sum(r['events'] for r in rows),'events')
    for r in rows:
        print(*(r[k] for k in ('stack','take','note95','noteMax','return95','returnMax','framePct','core0_max','core0_missed','usb_empty','rd_bytes')))
if __name__=='__main__':main()
