"""One R102 Bravo bar, lamp oracle and native panel actions during R112 OUT."""
from output import *
from walk import resume,load,meter,tap,read,clear,note

def proof(p,b):
    # The resident Bravo validates exactly R102's alternating pictures.
    # R110's live palette is a different payload and cannot pass this oracle.
    pause(.15)
    ask(b,'clear')
    for n in (1,2):
        ask(p,f'proof {n}')
        pause(.18)
        line=ask(b,'stat')
        print(line)
        expect(line,bad=0,pictures=n,lamps=55*n)
    ask(p,'proof 0')
    pause(.2)
    ask(b,'clear')

def select(p,i):
    resume(p)
    take(p,['library','@0.12','range 0 127','solo 0','@0.12'])
    load(p,i)
    clear(p)

def bar(p):
    select(p,53)
    with bravo_port() as b:
        try:
            proof(p,b)
            clear(p)
            output(p,2.4,[(.10,lambda:ask(b,'run 1 1'))])
            read(b,'stat',tx=24,completed=24,running=0,audio_oe=0,badmark=0)
            meter(p,sim=24,notes=6,held=0,pedal=0)
            read(p,'panel',drops=0)
        finally:
            ask(b,'stop',True)
            ask(b,'clear',True)

def small(p):
    select(p,5)
    output(p,2.4,[(.13,lambda:midi('90 30 55 90 40 56 90 4c 60')),
                  (2.03,lambda:midi('80 30 00 80 40 00 80 4c 00'))])
    meter(p,notes=3,hits=3,held=0,regions='00000007')

def stereo(p):
    resume(p)
    take(p,['library','@0.15','range 48 75','solo 0'])
    load(p,77)
    clear(p)
    output(p,2.4,[(.12,lambda:note(60,89)),(2.04,lambda:note(60,0))],gesture=91)
    m=meter(p,notes=1,hits=1,held=0)
    check(int(m['stereo']) and int(m['read']),'stereo and streaming')

def show(p):
    resume(p)
    take(p,['live','@0.15','flash','@0.1','panel','band'])
    clear(p)
    output(p,16.05,[],gesture=30)
    read(p,'iso',music=16000,hash='f4ced78e',misses=0,under=0,dma=0)
    read(p,'band',crc='cdca5ba3',frame=768000,held=0,active=0)
    read(p,'bars')
    read(p,'delta',faults=0)

def kill(p):
    resume(p)
    take(p,['live','@0.12'])
    clear(p)
    output(p,.57,[(.39,lambda:midi('90 62 7f 90 51 7f 80 51 00 80 62 00',1))],gesture=30)
    read(p,'ui',panic=1)
    read(p,'band',show=0,playing=0,active=0)
    clear(p)
    note(62,90)
    note(62,0)
    pause(.2)
    meter(p,nz=0)

if __name__=='__main__':
    authorize()
    quiet()
    with desk() as p:
        for name in sys.argv[1:]:
            print('CASE',name)
            quiet()
            dict(bar=bar,stereo=stereo,small=small,show=show,kill=kill)[name](p)
            read(p,'iso',mode=0,alt=0,mute=1,closefail=0,misses=0,under=0,dma=0,rx=0)
