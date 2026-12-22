"""Directed readback and quiet idle. No flashing. Close clients before --idle."""
from bench import *
def silent(a):
    print(ask(a,'panic'))
    pause(.15)
    print(ask(a,'clear'))
    pause(.34)
    for cmd,fields in [
        ('id',dict(audio_oe=0,sd_oe=0,mhz=144)),
        ('ui',dict(panic=1)),
        ('tree',dict(audio_oe=0,sd_oe=0)),
        ('iso',dict(mode=0,alt=0,mute=1,rx=0,closefail=0)),
        ('meter',dict(nz=0,peak=0,notes=0,held=0,pedal=0,active=0,tail=0,read=0)),
        ('state',dict(busy=0,err=0,errors=0))]:
        line=ask(a,cmd)
        print(line)
        expect(line,**fields)
if __name__=='__main__':
    authorize()
    with desk() as a:
        silent(a)
        guard()
        a.write(b'BOOTSEL\n')
    wait_path('2e8a','000f')
    check('RP2350' in directed('info','-d'),'ROM identity')
    print(directed('verify',base/'artifacts/APC-Live-R136-weact_r80.uf2')[-128:])
    print(directed('reboot','-a'))
    with desk() as a:
        pause(4.5)
        silent(a)
    with bravo_port() as b:
        print(ask(b,'stop'))
        print(ask(b,'clear'))
        pause(.15)
        line=ask(b,'stat')
        print(line)
        expect(line,cut=0,up=1,tx=0,running=0,audio_oe=0)
