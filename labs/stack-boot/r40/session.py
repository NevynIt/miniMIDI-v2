"""R40 only. One probe lock, B writes only, C remains a silent witness."""
import hashlib
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time

from protocol import DIGEST, IMAGE, PAGES, OFFER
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
    check('Active R40 by stack-boot (889b01215f98)' in state.splitlines(),'claim')
    g.gate()

def program(d,fd,path):
    with target.Route(d,fd,20,2).owned() as r:
        check(target.job(r)==B,'wrong B')
        g.gate()
        print(g.utc(),path.name,r.flash(path))
    time.sleep(.45)

def rescue(d,fd):
    live()
    with target.Route(d,fd,20,2).owned() as r:
        try:
            check(target.job(r)==B,'UID')
            with tempfile.TemporaryDirectory() as tmp:
                r.call(f'load_image {ROOT}/build/geometry.bin 0x20000000 bin; reg msp 0x2000ff00; reg primask 1; reg xpsr 0x01000000; resume 0x20000000; wait_halt 2000; dump_image {tmp}/jedec 0x20000f00 4')
                jedec=Path(tmp,'jedec').read_bytes()[1:]
                print(g.utc(),'SWD B',B,'JEDEC',jedec.hex())
                check(jedec[-1]==24,'review capacity')
        finally:
            r.call(target.WATCHDOG)
    time.sleep(.7)
    live()
    program(d,fd,SILENT)
    g.inspect(d,fd)
    print(g.utc(),'SWD rescue verified')

def interrupt(*args):
    raise InterruptedError('stop')

def main(mode):
    live()
    check(g.BOARDS[2][:3]==('B',2,B),'profile')
    with g.lock(g.PROBE) as fd:
        d=g.choose(g.link.discover(),g.PROBE)
        g.exclusive(d)
        print(g.utc(),d,'exclusive, operator absent')
        with g.Control(d,2) as c:
            g.idle(c)
            for cmd in ('INFO','VERSION','PINS 1','PINS 2','PINS 3'):
                print(c.ask(cmd))
        g.inspect(d,fd)
        try:
            if mode=='rescue':
                rescue(d,fd)
            elif mode=='trial':
                trial(d,fd)
        finally:
            with g.Control(d,2) as c:
                g.idle(c)
    print(g.utc(),'lock released')


PIN='fa691f7844b7ffdf9ee7fa0498149860e4220b71d058ebb9439c4b433cd88cb2'

def exercise(d,port,witness):
    start=time.monotonic()
    def elapsed(t):
        return round((time.monotonic()-t)*1000,2)

    def send(line):
        g.gate()
        port.write((line+'\n').encode())

    def ask(line,want):
        send(line)
        actual=port.read_until(size=96)
        print(elapsed(start),line[:12],actual.strip())
        check(actual==(want+'\n').encode(),f'{line[:12]} expected {want}')

    def observe():
        g.gate()
        witness.write(b'?')
        row=target.parse_role(d,3,witness.read_until(size=80))
        print(elapsed(start),'witness',row)
        check(row=='slot=3 role=C id=1 uid=5044187858B16B0C','C changed')

    def status(state,v=1):
        want=f'B {B} v{v} {state}'
        ask('STATUS',want)
        for key in (60,69,72):
            pitch=round(4400*2**((key-69)/12-v))
            ask(f'N{key:02x}',f'NOTE {key:02x} {pitch:04x}')
        observe()

    def returned(t,state,v=1,timeout=False):
        # Wait for the first complete identity report after reboot.
        time.sleep(1.51 if timeout else .045)
        port.timeout=.06
        try:
            while elapsed(t)<2800:
                send('\nSTATUS')
                line=port.read_until(size=96)
                if line.startswith(b'\0'):
                    print(elapsed(start),'reset NUL bytes',len(line)-len(line.lstrip(b'\0')))
                    line=line.lstrip(b'\0')
                if line:
                    print(elapsed(start),'first reply',line.strip(),'latency_ms',elapsed(t))
                    check(line==f'B {B} v{v} {state}\n'.encode(),'wrong boot')
                    break
            else:
                raise RuntimeError('No boot report')
        finally:
            port.timeout=.45
        status(state,v)

    def transfer(case,count=16):
        print(g.utc(),'case',case)
        t=time.monotonic()
        ask(OFFER,'READY')
        for i,page in enumerate(PAGES[:count]):
            if i==0 and case=='lost':
                ask('P1'+PAGES[1].hex(),'ORDER')
            if i==5 and case=='corrupt':
                page=bytes([page[0]^1])+page[1:]
            cmd=f'P{i:x}'+page.hex()
            ask(cmd, 'ACK' if i!=15 else ('BAD HASH' if case=='corrupt' else 'VERIFIED'))
            if i==0 and case=='lost':
                ask(cmd,'DUP')
                ask('P0'+PAGES[1].hex(),'CONFLICT')
            if i==3:
                observe()
        print(case,'bytes',count*256,'transfer_ms',elapsed(t))

    send('')  # discard any fragment received while the bridge was off
    status('ORIGINAL')
    for wrong in [OFFER.replace(B,g.BOARDS[3][2]),OFFER.replace('2040','2350'),
                  OFFER.replace('ABI1','ABI2'),OFFER[:-1]+'0']:
        print('negative',wrong[:50],wrong[-4:])
        ask(wrong,'REJECT TARGET_OR_IMAGE')
    ask('ACTIVATE '+DIGEST,'DENIED')
    transfer('lost',5)
    returned(time.monotonic(),'INTERRUPTED',timeout=True)
    transfer('corrupt')
    returned(time.monotonic(),'INTERRUPTED')
    transfer('unapproved')
    ask('ACTIVATE '+'0'*64,'DENIED')
    returned(time.monotonic(),'INTERRUPTED',timeout=True)
    transfer('failed')
    t=time.monotonic()
    ask('STALL '+DIGEST,'ARMED')
    returned(t,'ROLLBACK_WDT')
    transfer('accepted')
    t=time.monotonic()
    ask('ACTIVATE '+DIGEST,'ARMED')
    returned(t,'CONFIRMED',2)
    ask(OFFER,'LOCKED')
    t=time.monotonic()
    send('RESET')
    returned(t,'CONFIRMED',2)

def trial(d,fd):
    path=ROOT/'build/bootstrap.bin'
    original=path.read_bytes()
    check(hashlib.sha256(original).hexdigest()==PIN,'bootstrap changed')
    check('SWD rescue verified' in (ROOT/'results/rescue.txt').read_text(),'rescue first')
    live()
    try:
        program(d,fd,path)
        with target.Route(d,fd,10,2).owned() as r:
            print(r.call("mdw 0x200003c0 3; mdb 0x20000915 1; mdw 0x200005bc 1; mdw 0x40034000 2")[-520:])
        with g.Control(d,2) as c:
            g.idle(c)
            with g.bridge(d,c,2) as port,g.bridge(d,c,3) as witness:
                exercise(d,port,witness)
        g.gate()
        with tempfile.TemporaryDirectory() as tmp,target.Route(d,fd,15,2).owned() as r:
            r.call(f'dump_image {tmp}/read 0x10000000 49152')
            data=Path(tmp,'read').read_bytes()
            check(data[:36864]==original[:36864] and data[36864:40960]==IMAGE,'flash verification')
            tags=[0x40,255,255,255]*3+[0x40,0x22,0x44,255,0x40,0x11,0x44,0x88]
            check(data[40960:]==b''.join(bytes([t])*256 for t in tags).ljust(8192,b'\xff'),'journal')
            print(g.utc(),'resident + v1 intact, v2 exact, journal verified',bytes(tags).hex())
    finally:
        signal.signal(signal.SIGTERM,signal.SIG_IGN)
        signal.signal(signal.SIGINT,signal.SIG_IGN)
        g.cleaning=True
        print(g.utc(),'return to silent')
        program(d,fd,SILENT)
        g.inspect(d,fd)
        print(g.utc(),'restoration verified')

if __name__=='__main__':
    signal.signal(signal.SIGTERM,interrupt)
    main(sys.argv[1])
