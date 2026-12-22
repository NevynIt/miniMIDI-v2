"""R102 wired fault cases. Only Bravo's USB pull-up changes."""
from alpha import *

def edge(a,p,case):
    def log(port,s):
        row=ask(port,s)
        print(row,flush=True)
        return row
    def astate(): return log(a,'stat')
    def key(): return log(a,'keys')
    def bstate(): return log(p,'stat')
    print('CASE',case,flush=True)
    tree=expect(log(a,'tree'),cables='2/2',audio_oe=0,sd_oe=0)
    expect(ask(p,'stat'),up=1,running=0)
    ask(a,'clear');ask(p,'clear')
    old=int(tree['sim'])
    check(old&1,'Offline')
    if case=='invalid':
        log(p,'invalid')
        pause(.06)
        expect(astate(),rx=0,rejected=1,drops=0,stale=0,session=old)
        expect(bstate(),tx=1,ack=0)
        expect(key(),held=0,pedal=0,pad=0)
        return
    log(p,'hold')
    pause(.06)
    expect(astate(),rx=6,ack=6,session=old,keys=5,panel=1)
    expect(bstate(),tx=6,ack=6,wrong=0)
    k=expect(key(),held=3,down=2,pedal=1,pad=1)
    ask(a,'stall')
    if case=='spill':
        log(p,'spill')
        pause(.075)
        ready=expect(astate(),rx=6,keys=37,panel=1,drops=1,paused=1)
        check(int(ready['session'])!=old,'Stale session')
        ask(a,'resume')
        pause(.055)
        expect(astate(),rx=6,drops=1,stale=32)
        expect(bstate(),tx=39,ack=6,pictures=1,lamps=55,bad=0)
    elif case=='cut':
        log(p,'tail')
        pause(.04)
        expect(astate(),rx=6,keys=6,paused=1)
        expect(bstate(),tx=7,ack=6)
        start=time.monotonic()
        try:
            log(p,'cut')
            for _ in range(60):
                pause(.03)
                if int(pairs(ask(a,'tree'))['lost'])>int(tree['lost']): break
            print('Observed offline within %.1f ms'%((time.monotonic()-start)*1000))
            expect(log(a,'tree'),lost=int(tree['lost'])+1)
            pause(.012)
            status=expect(astate(),rx=6,stale=1,drops=0,paused=0)
            check(int(status['session'])&1==0,'Not offline')
            expect(key(),held=0,pedal=0,pad=0,cleared='3/1/1')
        finally:
            if not os.path.lexists(watch/'STOP'): log(p,'join')
        for _ in range(65):
            pause(.05)
            if int(pairs(ask(a,'tree'))['joins'])>int(tree['joins']):break
        pause(.055)
        info=expect(log(a,'tree'),joins=int(tree['joins'])+1,cables='2/2')
        expect(bstate(),running=0,up=1,tx=0,lamps=55,bad=0,pictures=1)
        expect(astate(),rx=6,stale=1,pictures=1,tx=61,done=61)
        check(int(info['sim'])!=old and int(info['sim'])&1,'Session did not renew')
    else: raise ValueError(case)
    expect(key(),held=0,down=0,pedal=0,pad=0,cleared='3/1/1',retire=int(k['retire'])+1)
    log(a,'pool')
    log(a,'load')
    ask(a,'clear');ask(p,'clear')
    log(p,'run 1 4')
    pause(.65)
    expect(bstate(),running=0,tx=24,ack=24,wrong=0)
    expect(astate(),rx=24,drops=0,stale=0,rejected=0)
    expect(key(),held=0,down=0,pedal=0,pad=0,hits='1/1/1/1')
    print('Fresh phrase passed')
if __name__=='__main__':
    authorize()
    with native(True) as a,bravo_port() as p:
        try:
            for case in sys.argv[1:]:
                check(case in ('cut','spill','invalid'),'Unknown')
                edge(a,p,case)
        finally:
            ask(p,'stop',True)
            ask(a,'resume',True)
