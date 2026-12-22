"""Rehearse the printed player card using native two-cable MIDI, with no card output."""
from trial import *

def tap(note,shift=False):
    message=f'90 {note:02x} 7f 80 {note:02x} 00'
    if shift: message=f'90 62 7f {message} 80 62 00'
    midi(message,1)
    pause(.06)

def note(k,v):
    midi(f'90 {k:02x} {v:02x}' if v else f'80 {k:02x} 00')

def read(p,cmd,**fields):
    line=ask(p,cmd)
    print(line)
    return expect(line,**fields)

def clear(p):
    ask(p,'clear')
    pause(.03)

def meter(p,**fields):
    return read(p,'meter',failed=0,starved=0,missing=0,dropped=0,clipped=0,**fields)

def resume(p):
    ask(p,'panic')
    pause(.08)
    tap(91)
    expect(ask(p,'ui'),panic=0)
    expect(ask(p,'iso'),mode=0,alt=0)

def home(p,page):
    if r.pairs(ask(p,'band'))['page']!='12':
        tap(98)
    tap(32+page)
    read(p,'band',page=page)

def live(p):
    resume(p)
    if r.pairs(ask(p,'band'))['library']=='1':tap(28,True)
    home(p,5)
    peaks=[]
    for i in [16,17,24,25]:
        clear(p)
        tap(i)
        pause(.34)
        peaks.append(int(meter(p,pads=1)['peak']))
    print('KICK',peaks)
    check(all(a<b for a,b in zip(peaks,peaks[1:])), 'kick dynamics')
    home(p,0)
    midi('b0 37 01',1)
    pause(.05)
    read(p,'panel',master=86)
    midi('b0 37 7f',1)
    pause(.05)
    read(p,'panel',master=83)
    clear(p)
    midi('b0 40 7f 90 3e 58 90 41 58 90 45 58')
    pause(.24)
    midi('80 3e 00 80 41 00 80 45 00')
    pause(.12)
    read(p,'band',held=3)
    midi('b0 40 00')
    pause(.56)
    read(p,'band',held=0)
    meter(p,notes=3)
    home(p,3)
    tap(83)
    pause(2.4)
    read(p,'band',playing=1)
    read(p,'panel',slot=1)
    tap(81)
    tap(81,True)
    clear(p)
    tap(93)
    tap(28,True)
    note(62,95)
    note(62,0)
    read(p,'ui',panic=1)
    read(p,'band',playing=0,held=0,active=0,library=0)
    meter(p,nz=0)
    tap(91)
    read(p,'ui',panic=0)
    home(p,0)
    clear(p)
    note(62,88)
    pause(.24)
    note(62,0)
    check(int(meter(p,notes=1)['nz'])>0,'fresh key')

routes={53:[2,0,0,6,10,0],77:[2,0,1,4,0],4:[1,3],5:[1,4]}
def ready(p,source):
    for _ in range(120):
        line=ask(p,'ui')
        if int(r.pairs(line)['phase']) not in [0,1,2,3,4]:
            print(line)
            expect(line,id=source,ord=0,phase=5,panic=0,faults=0)
            print(ask(p,'route'))
            return
        pause(.025)
    raise RuntimeError('No switch')

def browse(p,source):
    for _ in range(int(r.pairs(ask(p,'ui'))['depth'])):tap(0)
    for depth,pos in enumerate(routes[source]):
        for _ in range(120):
            state=r.pairs(ask(p,'ui'))
            if int(state['depth'])==depth and int(state['phase'])==0 and int(state['total'])>pos:
                break
            pause(.04)
        else: raise RuntimeError(f'No list {depth}, {state}')
        tap(32-8*(pos//8)+pos%8)
        expect(ask(p,'ui'),row=pos)
        tap(7)
    ready(p,source)

def wait_tail(p):
    for _ in range(380):
        pause(.1)
        if r.pairs(ask(p,'meter'))['active']=='0':return
    raise RuntimeError(ask(p,'meter'))

def library(p):
    resume(p)
    if r.pairs(ask(p,'band'))['library']=='0':tap(28,True)
    read(p,'band',library=1)
    # K4 reset to full range, then select 48..75.
    midi('b0 33 7f',1)
    pause(.1)
    midi('b0 33 01',1)
    pause(.12)
    for source,key in [(53,60),(77,60),(4,60),(5,60)]:
        print('BROWSE',source)
        if source==4:
            midi('b0 33 7f',1)
            pause(.1)
        browse(p,source)
        for velocity,seconds in [(46,.14),(101,2.1)]:
            clear(p)
            note(key,velocity)
            pause(seconds)
            note(key,0)
            wait_tail(p)
            m=meter(p,notes=1,hits=1,held=0,active=0)
            check(int(m['nz'])>0,'silent')
    tap(28,True)
    read(p,'band',library=0)

def load(p,source):
    ask(p,f'load {source} 0')
    pause(.1)
    ready(p,source)

def switch(p):
    resume(p)
    if r.pairs(ask(p,'band'))['library']=='0':tap(28,True)
    ask(p,'range 48 75')
    load(p,53)
    for target,oldkey,newkey in [(77,60,48),(53,48,60)]:
        clear(p)
        midi('b0 40 7f')
        note(oldkey,89)
        pause(.21)
        note(oldkey,0)
        load(p,target)
        note(newkey,71)
        pause(.27)
        note(newkey,0)
        meter(p,hits=2,tail=1,pedal=1,held=2)
        midi('b0 40 00')
        wait_tail(p)
        meter(p,active=0,tail=0,pedal=0,held=0)
    ask(p,'miss')
    ask(p,'load 77 0')
    pause(.18)
    read(p,'ui',phase=7,id=53)
    clear(p)
    note(60,70)
    pause(.15)
    note(60,0)
    meter(p,hits=1)
    load(p,77)

if __name__=='__main__':
    authorize()
    with desk() as p:
        try:
            for name in sys.argv[1:]:
                dict(live=live,library=library,switch=switch)[name](p)
        finally:
            ask(p,'panic',True)
