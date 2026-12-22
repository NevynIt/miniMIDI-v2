"""Local operator only. Pin R102 tools, require the assigned panel and explicit R133 lease."""
import sys
from pathlib import Path
d=Path(__file__).resolve().parents[1]
b=d/'build-r133'
sys.path.insert(0,str(b/'labs/usb-descriptors/r102'))
import rig as r
from alpha import directed, wait_path
from rig import (guard,ask,pause,check,panel,match,serial,expect,attr,alpha,devices,os,
                 contextmanager,bravo_port,subprocess,time,sn,bridge)
def lease():
    guard()
    state=subprocess.check_output([sys.executable,r.rounds,'status'],text=True).splitlines()
    check(f"Active R133 by dsp-vm ({os.environ['R133_CLAIM']})" in state,'lease')
    panel()
    for path in ('3-1','5-1','7-1'):
        check(attr(path,'power/runtime_status')=='active',path)
    guard()
def ident(product):
    wait_path('2e8a','0009')
    match('5-1',alpha,'2e8a','0009')
    check(attr('5-1','product')=='miniMIDI '+product,'image')
@contextmanager
def desk(product='R136'):
    ident(product)
    for _ in range(60):
        t=list(devices.glob('5-1:*/tty/ttyACM*'))
        if len(t)==1:
            path=Path('/dev/lab-serial')/t[0].name
            if path.is_char_device() and path.stat().st_rdev==os.makedev(*map(int,(t[0]/'dev').read_text().split(':'))):
                break
        pause(.05)
    else: raise RuntimeError('No confirmed Alpha tty')
    with serial.Serial(str(path),115200,timeout=3,write_timeout=.3,exclusive=True) as p:
        ident(product)
        pause(.12)
        p.reset_input_buffer()
        q=ask(p,'id')
        print(q,flush=True)
        expect(q,uid=alpha,audio_oe=0,sd_oe=0)
        if product=='R136':
            check(q.startswith("R136 "),"Wrong build")
            expect(q,mhz=144)
        yield p
def park(rom=False):
    with desk() as a:
        print(ask(a,'panic'));pause(.1)
        for cmd,req in [('tree',{}),('ui',dict(panic=1)),('iso',dict(mode=0,alt=0)),('meter',dict(active=0,held=0))]:
            q=ask(a,cmd);print(q,flush=True);expect(q,**req)
        if rom:
            guard();a.write(b'BOOTSEL\n')
def enter():
    wait_path('2e8a','000f')
    info=directed('info','-d')
    check('RP2350' in info,'chip')
    print(info[:440],flush=True)

def stage(sha):
    path=b/'store/build-stage/usb103.uf2'
    check(r.digest(path)==sha,'reviewed image required')
    with bravo_port() as p: expect(ask(p,'stat'),running=0,audio_oe=0,cut=0)
    park(True)
    enter()
    print(directed('load','-v','-x',path)[-90:])
    ident('R103')
    with bridge(sn,2,alpha) as p:
        p.timeout=.6
        q=ask(p,'id');print(q,flush=True)
        expect(q,uid=alpha,via='uart',build='R133W',audio_oe=0,sd_oe=0)
        lease()
        ident('R103')
        p.write(b'add-native01\n')
        end=time.monotonic()+284
        lines=b''
        try:
            while time.monotonic()<end:
                guard()
                lines+=p.read_until()
                if lines.endswith(b'\n'):
                    print(lines.decode().strip(),flush=True)
                    if lines.startswith(b'END '):break
                    lines=b''
            else: raise RuntimeError('timeout')
        except BaseException:
            p.write(b'!')
            raise
        expect(lines.decode(),**{'pass':1,'lost':0,'abort':0,'audio_oe':0,'sd_oe':0})
    pause(1)
    park()
if __name__=='__main__':
    lease()
    if sys.argv[1]=='inspect':
        park()
        with bravo_port() as p:print(ask(p,'stat'))
    elif sys.argv[1]=='stage':stage(sys.argv[2])
