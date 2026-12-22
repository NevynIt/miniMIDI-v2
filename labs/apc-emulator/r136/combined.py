"""One R102 Bravo bar, lamp oracle and native panel actions during R112 OUT."""
from output import *
from matrix import fresh

def proof(p,b):
    # The resident Bravo validates exactly R102's alternating pictures.
    # R136's live palette is a different payload and cannot pass this oracle.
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

def bar(p,b):
    fresh(p,'resident SF2 plus live panel and load',25)
    proof(p,b)
    # Highlight 1 and reload while Bravo is playing its first chord.
    output(p,2.4,[(.10,lambda:ask(b,'run 1 1')),
                  (.18,lambda:midi('90 20 7f 80 20 00 90 07 7f 80 07 00',1))])
    line=ask(b,'stat')
    print(line)
    expect(line,tx=24,completed=24,running=0,audio_oe=0,badmark=0)
    expect(ask(p,'meter'),sim=24,notes=6,held=0,pedal=0)
    expect(ask(p,'ui'),id=25,raw=0,panic=1)

def dsbar(p,b):
    fresh(p,'DS one voice with live bar',71,(48,75),1)
    pause(.15)
    ask(b,'clear')
    output(p,2.4,[(.10,lambda:ask(b,'run 1 1'))])
    line=ask(b,'stat')
    print(line)
    expect(line,tx=24,completed=24,running=0,audio_oe=0,badmark=0)
    expect(ask(p,'meter'),sim=24,notes=6,held=0,pedal=0)

def stereo(p):
    fresh(p,'transposed stereo with card',71,(48,75))
    output(p,2.4,[(.12,lambda:midi('90 3c 59')),(2.21,lambda:midi('80 3c 00'))])
    fresh(p,'root pitch with card',71,(48,75))
    output(p,2.4,[(.12,lambda:midi('90 4b 59')),(2.21,lambda:midi('80 4b 00'))])

if __name__=='__main__':
    authorize()
    quiet()
    with desk() as p:
        try:
            if 'bar' in sys.argv or 'dsbar' in sys.argv:
                with bravo_port() as b:
                    try:
                        if 'bar' in sys.argv:
                            bar(p,b)
                        if 'dsbar' in sys.argv:
                            dsbar(p,b)
                    finally:
                        ask(b,'stop',True)
                        ask(b,'clear',True)
            if 'stereo' in sys.argv:
                stereo(p)
        finally:
            safety(p)
