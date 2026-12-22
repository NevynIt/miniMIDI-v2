"""One session per condition. Deliberate 1 ms host ISR, one local clock per board."""
from test112 import *

def report(a,p,path,mode,bars,speed,paint,sectors,scattered,show,duration):
    quiet()
    rack=ready(a)
    check(not sectors or rack['ready']=='1','Storage preload not admitted')
    expect(ask(p,'stat'),up=1,cut=0,running=0,audio_oe=0)
    expect(ask(a,'iso'),mode=0,alt=0)
    d=dict(test=path.name,mode=mode,bars=bars,speed=speed,paint=paint,sectors=sectors,
           scatter=scattered,show=show,duration=duration)
    print(path.stem,mode,bars,speed,paint,sectors,scattered,show,duration,flush=True)
    total=bars*24
    try:
        if mode:
            quiet()
            expect(ask(a,f'open {mode} 20500'),ok=1,alt=mode)
            watch_for(a,.085,mode)
            d['warm']=ask(a,'iso')
            expect(d['warm'],mode=mode,expired=0,dma=0)
        ask(p,'clear');ask(a,'clear')
        if paint: ask(a,f'paint {paint}')
        if sectors:ask(a,f'read {sectors} {scattered}')
        if show: d['play']=ask(a,'play 2')
        if bars:ask(p,f'run {bars} {speed}')
        if show and sectors and path.stem=='backoff':
            watch_for(a,5,mode)
            d['underLoad']=ask(a,'load')
            d['backoff']=ask(a,'suspend')
            watch_for(a,.13,mode)
            d['drained']=ask(a,'reads')
            expect(d['drained'],busy=0,errors=0)
            d['afterSuspend']=ask(a,'iso')
            watch_for(a,duration-5.13,mode)
        else:
            watch_for(a,duration,mode)
        d['load']=ask(a,'load')
        if sectors: d['stopReads']=ask(a,'suspend')
        if paint: ask(a,'paint 0')
        if mode:d['iso']=ask(a,'close')
        watch_for(a,.07,0)
        d['host']=ask(a,'stat')
        d['keys']=ask(a,'keys')
        d['device']=ask(p,'stat')
        if show:d['score']=ask(a,'score')
        if sectors:
            until=time.monotonic()+1.6
            while True:
                d['read']=ask(a,'reads')
                if pairs(d['read'])['busy']=='0':break
                check(time.monotonic()<until,'Read timed out')
                watch_for(a,.04,0)
    finally:
        if mode:ask(a,'kill',True)
        ask(p,'stop',True)
        ask(a,'paint 0',True)
        if sectors:ask(a,'suspend',True)
    for k in ['load','iso','score','read','host','device','keys']:
        if k in d:print(d[k],flush=True)
    path.write_text(json.dumps(d,indent=1)+'\n')
    if total:
        for port,k,role,width in [(a,'rx','alpha',3),(p,'tx','bravo',4)]:
            count=int(pairs(d['host' if role=='alpha' else 'device'])[k])
            d[role]=series(port,count,width)
    path.write_text(json.dumps(d,indent=1)+'\n')
    expect(d['host'],sd_oe=0,audio_oe=0)
    expect(d['device'],audio_oe=0,up=1)
    if mode: expect(d['iso'],alt=0,expired=0,dma=0,closefail=0)
    if sectors:expect(d['read'],bad=0,lost=0,busy=0,errors=0)
    quiet()

def run():
    authorize()
    with desk() as a,bravo_port() as p:
        mode=pairs(ask(a,'id'))['variant']
        check(sys.argv[1]==mode,'Variant mismatch')
        folder=out/mode/'takes'
        folder.mkdir(exist_ok=True)
        for arg in sys.argv[2:]:
            label,values=arg.split('=')
            path=folder/(label+'.json')
            check(label.replace('-','').isalnum() and not path.exists(),'Unique take name')
            m,n,v,paint,s,scatter,show,ms=map(int,values.split(','))
            check(0<=m<=3 and 0<=n<=16 and 1<=v<=32 and 0<=paint<=1000 and
                  s in (0,1,4,8,32,64) and 0<=scatter<=1 and 0<=show<=1 and
                  (not show or (m&1 and ms>=16100)) and max(200,2000*n/v+90)<=ms<=19000,'Limits')
            report(a,p,path,m,n,v,paint,s,scatter,show,ms/1000)
if __name__=='__main__':run()
