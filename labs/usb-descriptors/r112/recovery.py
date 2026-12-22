"""Card masked, host lease expiry, Panic during the real first Halo note.
After Panic, check silent SOFs while the physical Bravo phrase finishes."""
from test112 import *

def recovery(a,p):
    ready(a)
    def log(cmd):
        s=ask(a,cmd)
        print(cmd,s,flush=True)
        return s
    def silence():
        quiet()
        expect(log('open 3 7500'),ok=1,alt=3)
        watch_for(a,.10,3)
    try:
        log('mask 1')
        expect(log('open 3 7500'),ok=0,reason=2,alt=0)
        expect(log('iso'),mode=0,alt=0)
        log('mask 0')
        silence()
        # Withhold the automatic renewals. Keep watching stop flags.
        watch_for(a,.56,0)
        x=expect(log('iso'),mode=0,alt=0,music=0,closefail=0)
        check(395<=int(x['frames'])<=408,'Expected 400 ms lease')
        check(x['z']==x['tx'],'Lease lost with nonzero audio')
        silence()
        ask(p,'clear');ask(a,'clear')
        ask(a,'paint 7')
        ask(a,'read 64 1')
        ask(a,'play 2')
        watch_for(a,3.10,3)
        ask(p,'run 8 8')
        watch_for(a,1.15,3)
        before=expect(log('iso'),mode=3,mute=0,under=0)
        check(4100<int(before['music'])<4374,'Unexpected phase')
        begin=time.monotonic_ns()
        muted=expect(log('panic'),mute=1)
        print('Panic round trip us',(time.monotonic_ns()-begin)//1000)
        watch_for(a,.14,3)
        after=expect(log('iso'),mode=3,mute=1,under=0,music=muted['music'],hash=muted['hash'])
        check(int(after['z'])-int(muted['z'])==int(after['frames'])-int(muted['frames'])>100,'Panic tail')
        x=expect(log('score'),busy=0,got=1,gates=0,voices=0,on=1,off=1)
        y=expect(log('reads'),busy=0,errors=0,bad=0)
        check(y['bytes']==y['matched'],'Read on shutdown')
        watch_for(a,.92,3)
        expect(log('iso'),mode=3,mute=1,under=0,music=muted['music'],hash=muted['hash'])
        expect(log('reads'),busy=0,reads=y['reads'])
        ask(a,'paint 0')
        expect(log('close'),alt=0,mode=0)
        watch_for(a,.04,0)
        expect(log('stat'),ack=192,rx=192)
        expect(log('keys'),held=0,pad=0,pedal=0)
        stat=ask(p,'stat')
        print(stat,flush=True)
        expect(stat,ack=192,wrong=0,bad=0,running=0)
        log('tree')
    finally:
        ask(a,'kill',True)
        ask(a,'paint 0',True)
        ask(p,'stop',True)
        ask(a,'mask 0',True)
if __name__=='__main__':
    authorize()
    with desk() as a,bravo_port() as p:recovery(a,p)
