import csv,json,math,sys
from pathlib import Path
def rows(file):
    with open(str(file)+'.csv') as f:return list(csv.DictReader(f))
def profile(name,a):
    s=sorted(a)
    out.writerow([device,name,len(s),*[s[math.ceil(len(s)*p/100)-1] for p in (50,95,99,100)],sum(x>=10000 for x in s)])
def run(calls,k):
    # integer units of 1/1000 byte at 288000 bytes per second
    full=k*1024000
    q=low=full
    lost=0
    for us in calls:
        q=min(q,full-2048000)-us*288
        lost+=max(0,-q)
        q=max(0,q)
        low=min(low,q)
        q+=2048000
    return low//1000,(lost+5999)//6000
gold=rows(Path(sys.argv[1])/'R269/golden')
assert len(gold)==8640
for g in gold:
    if g['mode']=='0':
        assert int(g['misses'])==max(0,25+int(g['stall_blocks'])+int(g['deferred'])-int(g['capacity_blocks']))
data={}
out=csv.writer(open('latency.csv','w'),lineterminator='\n')
out.writerow('device op n p50_us p95_us p99_us max_us stalls10ms'.split())
for device in ('sd','usb'):
    read=rows(device)
    write=rows(device+'-save')
    for op,size in [('cold',512),('cold',2048),('cold',8192),('random',2048),('interleave',2048),('save',8192),('sync',0),('mkdir',0)]:
        for load in ([0] if op in ('save','sync','mkdir') else [0,1]):
            group=[r for r in read+write if r['op']==op and int(r['requested'])==size and int(r['load'])==load]
            assert group and all(int(r['bytes'])==size and not int(r['error']) for r in group)
            profile(f'{op}-{size}-L{load}',[int(r['us']) for r in group])
    paced=rows(device+'-paced')
    assert all((int(r['underruns'])==0)==(r['pages']=='8') for r in paced)
    scores=rows(device+'-scores')
    print(device,'paced missed blocks',[int(r['underruns']) for r in paced],'score clean',sum(int(r['clean']) for r in scores),'/',len(scores),'worst us',max(int(r['worst']) for r in scores))
    saves=[int(r['span_us']) for r in write if r['op']=='save' and r['requested']=='8192']
    for rep in ('1','2'):
        a=[int(r['span_us']) for r in read if r['op']=='cold' and r['requested']=='2048' and r['load']=='1' and r['rep']==rep]
        assert len(a)==128 and len(saves)==192
        for mode in ('read','mixed','40ms'):
            calls=a.copy()
            if mode=='mixed':
                for i in range(32):calls[4*i+3]+=saves[i]
            if mode=='40ms':calls[32]+=40000
            name=f'{device}-{rep}-{mode}'
            data[name]=calls
            need=next(k for k in range(2,4097,2) if not run(calls,k)[1])
            gap=math.ceil(max(calls)*3/2000)
            print(name,'peak_us',max(calls),'R269 isolated KiB',math.ceil((25+gap)/16),'first KiB',need,'16KiB (low B, lost frames)',run(calls,16))
Path('calls.json').write_text(json.dumps(data))
