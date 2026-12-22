"""Finite digital rehearsal on the verified scan. No card or speaker output."""
from trial import *

def ui(p):
    for _ in range(120):
        line=ask(p,'ui')
        if int(r.pairs(line)['phase']) not in [1,2,3,4]:
            print(line)
            return line
        pause(.025)
    raise RuntimeError('No switch')

def ready(p,source,ordinal=0):
    print(ask(p,f'load {source} {ordinal}'))
    pause(.06)
    expect(ui(p),phase=5,id=source,ord=ordinal,panic=0,faults=0)

def meter(p,**values):
    line=ask(p,'meter')
    print(line)
    return expect(line,failed=0,**values)

def fresh(p,name,source,limits=(0,127),solo=0):
    print('CASE',name)
    take(p,['panic','@0.07','play','@0.05',f'range {limits[0]} {limits[1]}',f'solo {solo}',f'inspect {source} 0','zone 0'])
    ready(p,source)
    take(p,['clear','@0.025'])

def strike(key,v,t):
    midi(f'90 {key:02x} {v:02x}')
    pause(t)
    midi(f'80 {key:02x} 00')

def sf(p):
    fresh(p,'resident hit',7,(75,75))
    for _ in range(8):
        strike(75,90,.041)
    pause(.08)
    meter(p,notes=8,hits=8,read=0,missing=0)
    fresh(p,'mapped drum kit',7)
    for k in (34,35,36,39,42,75,76):
        strike(k,48 if k%2 else 115,.12)
    pause(.15)
    meter(p,notes=7)
    fresh(p,'natural tail',25)
    strike(60,92,1.63)
    meter(p,hits=1,active=0,read=0)
    fresh(p,'loop reuse',47)
    strike(72,92,1.5)
    meter(p,hits=1,read=0)
    fresh(p,'stereo pair',37)
    strike(60,80,5.45)
    meter(p,hits=2)
    fresh(p,'transposed chord',37)
    midi('90 24 46 90 28 46 90 2b 46')
    pause(1.6)
    meter(p,notes=3,hits=6)
    midi('80 24 00 80 28 00 80 2b 00')
    pause(.25)
    meter(p,held=0)

def ds(p):
    fresh(p,'short velocity layers',67,(84,84))
    print(ask(p,'zone 8'))
    for v in (45,110,48,125):
        strike(84,v,1.12)
        meter(p)
    for v in (119,38,116,39):
        strike(84,v,.053)
        midi('90 51 7f 80 51 00',1)
        pause(.035)
    meter(p)
    fresh(p,'sequential strikes',72,(60,60))
    for v in (85,95,85,95):
        strike(60,v,.28)
        pause(.28)
        meter(p)
    fresh(p,'single stereo loop',73,(60,60))
    strike(60,96,10.65)
    meter(p,hits=1)
    fresh(p,'complete mapping',71)
    strike(75,93,3.8)
    meter(p,hits=1)
    fresh(p,'transposed stereo chord',71,(48,75))
    midi('90 30 55 90 34 44 90 37 33')
    pause(1.65)
    meter(p,notes=3,hits=3)
    midi('80 30 00 80 34 00 80 37 00')
    pause(.5)
    meter(p,held=0)
    fresh(p,'eight simultaneous layers',86,(21,21))
    strike(21,70,1.0)
    meter(p)
    fresh(p,'one layer',86,(21,21),1)
    strike(21,70,3.15)
    meter(p)

def transitions(p):
    fresh(p,'pedal SF2 DS SF2',47,(48,75))
    midi('b0 40 7f')
    strike(60,81,.125)
    meter(p,held=1,pedal=1)
    ready(p,71)
    strike(48,85,.12)
    check(int(meter(p,held=2,pedal=1)['tail'])>0,'tail voice missing')
    midi('b0 40 00')
    pause(1)
    meter(p,held=0,pedal=0)
    midi('b0 40 7f')
    strike(48,96,.18)
    ready(p,47)
    strike(65,91,.125)
    check(int(meter(p,held=2,pedal=1)['tail'])>0,'tail voice missing')
    midi('b0 40 00')
    pause(.6)
    meter(p,held=0,pedal=0)
    take(p,['panic','@0.06','play','@0.05','clear','miss','load 71 0','@0.12'])
    expect(ui(p),id=47,phase=7,error=3)
    strike(60,90,.09)
    check(int(meter(p,hits=1)['nz'])>0,'old voice after error')
    midi('90 43 7f 80 43 00',1)
    pause(.15)
    expect(ui(p),id=71,phase=5)
    ready(p,47)
    take(p,['clear','load 71 0','@0.09'])
    strike(62,95,.12)
    midi('90 06 7f 80 06 00',1)
    pause(.4)
    expect(ui(p),id=47,phase=6)
    meter(p,notes=1,hits=1)
    midi('90 62 7f 90 51 7f 80 51 00 80 62 00',1)
    pause(.08)
    expect(ui(p),panic=1)
    take(p,['clear','@0.03'])
    strike(60,99,.09)
    meter(p,notes=0,nz=0,active=0)
    midi('90 5b 7f 80 5b 00',1)
    pause(.08)
    strike(60,99,.09)
    meter(p,notes=1,hits=1)

if __name__=='__main__':
    authorize()
    with desk() as p:
        try:
            expect(ask(p,'state'),complete=1,err=0,skip=0,total=786,sf=67,ds=25,kept=92,over=0)
            expect(ask(p,'iso'),mode=0,alt=0)
            for name in sys.argv[1:]:
                {'sf':sf,'ds':ds,'switch':transitions}[name](p)
        finally:
            print(ask(p,'panic',True))
