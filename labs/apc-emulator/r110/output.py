"""Finite R112 OUT only. Requires Jill's unchanged, empty-jack panel."""
from trial import *
def quiet():
    guard()
    check(not os.path.lexists(r.watch/'SILENT'),'SILENT')
def safety(p):
    p.write(b'!\npanic\nmute\n')
    previous=p.timeout
    p.timeout=.5
    for _ in range(6):
        line=p.read_until().decode('ascii','replace').strip()
        if line.startswith('ISO '):
            p.timeout=previous
            print(line)
            expect(line,mode=0,alt=0,mute=1,closefail=0,rx=0)
            return
    p.timeout=previous
    raise RuntimeError('No closure readback')
def output(p,duration,events,show=False,gesture=None):
    quiet()
    expect(ask(p,'iso'),mode=0,alt=0,closefail=0)
    expect(ask(p,'ui'),panic=0)
    try:
        quiet()
        if gesture:
            midi(f'90 62 7f 90 {gesture:02x} 7f 80 {gesture:02x} 00 80 62 00',1)
            pause(.022)
            expect(ask(p,'iso'),mode=1,alt=1)
        else:
            expect(ask(p,'cardshow' if show else f'card {int(duration*1000)+450}'),mode=1,alt=1)
        t=time.monotonic()
        due=0
        while time.monotonic()-t<duration:
            quiet()
            at=time.monotonic()-t
            if at>=due:
                p.write(b'*')
                due=at+.08
            if events and events[0][0]<=at:
                events.pop(0)[1]()
            time.sleep(.007)
        quiet()
    finally:
        safety(p)
    pause(.06)
    print(ask(p,'meter'))
    print(ask(p,'ui'))
if __name__=='__main__':
    authorize()
    quiet()
    with desk() as p:
        take(p,['play','@0.03','live','@0.05','band','clear','@0.03'])
        output(p,16.055,[],True)
        take(p,['band','delta','iso'])
