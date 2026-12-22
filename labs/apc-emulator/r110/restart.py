"""One deliberate digital SHOW after watchdog restart. Leave the client closed until Stop."""
from trial import *
def restart(mode):
    with desk() as p:
        ask(p,'panic')
        pause(.12)
        expect(ask(p,'ui'),panic=1)
        expect(ask(p,'iso'),mode=0,alt=0,mute=1,rx=0)
        expect(ask(p,'band'),active=0,playing=0)
        guard()
        p.write(f'restart {mode}\n'.encode())
    pause(23.4 if mode<4 else 5.4)
    with desk() as p:
        try:
            print('RESTART',mode)
            for cmd in ('tree','panel','band','delta','bars','meter','state','iso'):
                line=ask(p,cmd)
                print(line)
                if cmd=='tree':
                    expect(line,host=int(mode in (2,3,4)),sd_oe=0,audio_oe=0)
                if cmd=='panel':expect(line,mode=mode,drops=0)
                if cmd=='iso':expect(line,mode=0,alt=0,tx=0,rx=0)
                if cmd=='band':
                    expect(line,flash=1,show=0,playing=0,held=0,active=0,done=int(mode<4),
                        frame=768000 if mode<4 else 0,verified=int(mode>=2),usb=int(mode==3))
                if cmd=='delta':
                    duet=mode in (1,3)
                    expect(line,asked=int(duet),accepted=int(duet),ons=4*duet,offs=4*duet,faults=0)
        finally:
            ask(p,'panic',True)
if __name__=='__main__':
    authorize()
    for arg in sys.argv[1:]:
        assert arg in '01234' and len(arg)==1
        restart(int(arg))
