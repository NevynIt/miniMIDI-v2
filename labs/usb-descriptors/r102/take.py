"""Two matched 8-bar runs on wired R9. No audio or storage class."""
from alpha import *

def series(p,n,width):
    result=[]
    for i in range(0,n,8):
        line=ask(p,'times '+str(i))
        check(line.startswith('T '),'Timeline')
        result.extend([int(x) for x in part.split(',')] for part in line.split()[1:])
    check(len(result)==n and all(len(r)==width for r in result),'Timing count')
    return result
def take(a,p,bars,pace,refresh):
    n=bars*24
    print('Take',bars,pace,refresh,flush=True)
    tree=expect(ask(a,'tree'),cables='2/2',audio_oe=0,sd_oe=0)
    check(int(tree['sim'])&1,'Missing replay')
    expect(ask(p,'stat'),up=1,running=0,audio_oe=0)
    ask(p,'clear');ask(a,'clear')
    try:
        if refresh: ask(a,f'paint {refresh}')
        ask(p,f'run {bars} {pace}')
        pause(.09+bars*2/pace)
        if refresh: ask(a,'paint 0')
        pause(.05)
        result={k:ask(port,cmd) for k,port,cmd in
                [('load',a,'load'),('host',a,'stat'),('keys',a,'keys'),('device',p,'stat')]}
    finally:
        ask(p,'stop',True)
        ask(a,'paint 0',True)
    print(*result.values(),sep='\n',flush=True)
    expect(result['load'],fail=0,over=0,missed=0)
    h=expect(result['host'],session=tree['sim'],keys=14*bars,panel=10*bars,rx=n,ack=n,completed=n,badmark=0,miss=0,drops=0,stale=0,
             rejected=0,other=0,paused=0,paint=0,sd_oe=0,audio_oe=0)
    expect(result['keys'],held=0,down=0,pedal=0,pad=0,hits='/'.join([str(bars)]*4),knobs=2*bars,unknown=0)
    lamps=55*int(h['pictures'])
    check((lamps>0)==bool(refresh),'Paint not as requested')
    expect(result['host'],tx=n+lamps,done=n+lamps)
    expect(result['device'],up=1,cut=0,running=0,tx=n,completed=n,badmark=0,ack=n,wrong=0,lamps=lamps,pictures=h['pictures'],
           bad=0,partial=0,txhash=h['hash'],hash=h['lamps'],audio_oe=0)
    result.update(bars=bars,pace=pace,refresh=refresh,alpha=series(a,n,3),bravo=series(p,n,4))
    return result
if __name__=='__main__':
    authorize()
    out=b/sys.argv[1]
    out.mkdir(exist_ok=False)
    with native(True) as a,bravo_port() as p:
        for i,k in enumerate(sys.argv[2:]):
            bars,pace,refresh=map(int,k.split(','))
            check(1<=bars<=16 and 1<=pace<=32 and (refresh==0 or 7<=refresh<=1000),'Bounds')
            item=take(a,p,bars,pace,refresh)
            (out/f'take{i}.json').write_text(json.dumps(item,indent=1)+'\n')
