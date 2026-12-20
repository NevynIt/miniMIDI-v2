"""R41 exclusive YD session. R29 scoped guard and R40 verified rescue path."""
import hashlib
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'r40'))
from protocol import IMAGE
ROOT = Path(__file__).resolve().parent
LABS = Path('/workspace/miniMIDI-v2/labs')
LEDGER = LABS/'orchestration/rounds/rounds.py'
GUARD = LABS/'usb-descriptors/r29'
if hashlib.sha256((GUARD/'guard.py').read_bytes()).hexdigest() != 'd3775761459a367de1e3a87e381995e226c1dcde88961c5392827278280f92d4':
    raise ValueError('review guard')
sys.path.insert(0,str(GUARD))
import guard as g
from guard import check, target

B = '50447350C057631C'
SILENT = g.hub/'artifacts/probe-hub-workbench.uf2'

def live():
    g.gate()
    state=subprocess.check_output(['python3',LEDGER,'status'],text=True)
    check('Active R41 by stack-boot (a32c13a0870a)' in state.splitlines(),'claim')
    g.gate()

PINS = ['e320c9d29e27f54c7113a6bafe8275c7e7c31f53a713c4b4416b907cef05d62f', '0ce80136e7e9cbd79b1e24d466295890ff23806a98e3c755d8140f2c5a16ac1c']
IDS = ['5044187888936B1C',B,'5044187858B16B0C']

def program(d,fd,i,path):
    with target.Route(d,fd,20,i).owned() as r:
        check(target.job(r)==IDS[i-1],'SWD UID')
        g.gate()
        print(g.utc(),path.name,r.flash(path))
    time.sleep(.35)

def exercise(port):
    start=time.monotonic()
    def ms(t):
        return round((time.monotonic()-t)*1000,2)

    def send(cmd):
        g.gate()
        port.write((cmd+'\n').encode())
        reply=port.read_until(size=100)
        print(ms(start),cmd,reply)
        check(reply.endswith(b'\n'),'incomplete response')
        return reply.decode().strip()

    def ask(cmd,response):
        check(send(cmd)==response,cmd+' expected '+response)

    def witness():
        ask('CSTATUS','1 C '+IDS[2]+' WITNESS')

    def status(state,v=1):
        ask('BSTATUS',f'1 B {B} v{v} {state}')
        ask('BNOTE','1 60 '+('1308' if v==1 else '654'))
        witness()

    def boot(cmd,state,v=1):
        t=time.monotonic()
        ask(cmd,'SENT')
        time.sleep(.045)
        for _ in range(70):
            reply=send('BSTATUS')
            if reply not in ('NO WRITE','NO REPLY'):
                check(reply==f'1 B {B} v{v} {state}','unexpected boot')
                print('BOOT',cmd,state,ms(t),'ms')
                status(state,v)
                return
            time.sleep(.012)
        raise TimeoutError('no boot')

    def stage(name,pages=16):
        t=time.monotonic()
        print('CASE',name)
        ask('BBEGIN','1 READY')
        for i in range(pages):
            if i==3:
                witness()
            if name=='retry' and i==4:
                ask('BX4','EXHAUSTED 3')
            elif name=='accept' and i in (2,15):
                ask(f'BL{i:x}','2 DUP' if i==2 else '2 VERIFIED DUP')
            else:
                ask(f'BP{i:x}','1 VERIFIED' if i==15 else '1 ACK')
        print('TRANSFER',name,pages,ms(t),'ms')

    port.timeout=1
    port.write(b'\n')
    ask('ID','A '+IDS[0])
    status('ORIGINAL')
    for cmd in ('CBEGIN','CP0','CARM'):
        ask(cmd,'1 REJECT PEER')
    ask('BDENY','1 DENIED')
    stage('retry',5)
    ask('SESSION','USED')
    port.write(b'RESET\n')
    time.sleep(.25)
    print('A restart residue',port.read_all())
    port.write(b'\n')
    ask('SESSION','FRESH')
    port.write(b'\n')
    ask('ID','A '+IDS[0])
    witness()
    time.sleep(1.55)
    status('INTERRUPTED')
    stage('restart',6)
    boot('BRESET','INTERRUPTED')
    ask('BP6','1 DENIED')
    stage('deny')
    ask('BDENY','1 DENIED')
    time.sleep(1.8)
    status('INTERRUPTED')
    stage('stall')
    boot('BSTALL','ROLLBACK_WDT')
    stage('accept')
    boot('BARM','CONFIRMED',2)
    boot('BRESET','CONFIRMED',2)
    ask('BBEGIN','1 LOCKED')
    witness()

def readback(d,fd,images):
    for i,img in images.items():
        g.gate()
        with tempfile.TemporaryDirectory() as tmp,target.Route(d,fd,20,i).owned() as r:
            r.call(f'dump_image {tmp}/read 0x10000000 49152')
            data=Path(tmp,'read').read_bytes()
            expected=img.read_bytes()
            if i==2:
                tags=[0x40,255,255,255]*3+[0x40,0x22,0x44,255,0x40,0x11,0x44,0x88]
                expected=expected[:36864]+IMAGE+b''.join(bytes([t])*256 for t in tags).ljust(8192,b'\xff')
            check(data==expected,'unexpected flash slot '+str(i))
            print(g.utc(),'exact flash',i,hashlib.sha256(data).hexdigest())

def interrupt(*args):
    raise InterruptedError('stop')

def main():
    live()
    check(sys.argv[1:]==['--assigned','a32c13a0870a'],'R41 only')
    images={i:ROOT/'build'/('ABC'[i-1]+'.bin') for i in (1,2,3)}
    for i,img in images.items():
        check(hashlib.sha256(img.read_bytes()).hexdigest()==PINS[int(i!=1)],'image changed')
        check(g.BOARDS[i][2]==IDS[i-1],'slot registry')
    with g.lock(g.PROBE) as fd:
        d=g.choose(g.link.discover(),g.PROBE)
        g.exclusive(d)
        print(g.utc(),d,'exclusive, operator absent')
        with g.Control(d,2) as c:
            g.idle(c)
            for cmd in ('INFO','VERSION','PINS 1','PINS 2','PINS 3'):
                print(c.ask(cmd))
        g.inspect(d,fd)
        touched=[]
        try:
            for i in (3,2,1):
                live()
                touched.append(i)
                program(d,fd,i,images[i])
            with g.Control(d,2) as c:
                g.idle(c)
                with g.bridge(d,c,1) as port:
                    exercise(port)
            readback(d,fd,images)
        finally:
            signal.signal(signal.SIGTERM,signal.SIG_IGN)
            signal.signal(signal.SIGINT,signal.SIG_IGN)
            g.cleaning=True
            failures=[]
            for i in reversed(touched):
                try:
                    program(d,fd,i,SILENT)
                except Exception as e:
                    failures.append(str(e))
            time.sleep(4)
            g.inspect(d,fd)
            with g.Control(d,2) as c:
                g.idle(c)
            check(not failures,str(failures))
    print(g.utc(),'released silent')

if __name__=='__main__':
    signal.signal(signal.SIGTERM,interrupt)
    main()
