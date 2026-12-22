"""Operator-only R9 helpers. No discovery, scans, or writes at import time."""
from pathlib import Path
from contextlib import contextmanager
import hashlib, json, os, re, struct, subprocess, sys, tempfile, time
import serial

root=Path(__file__).resolve().parents[1]
b=root/'build/r102'
probe_lab=Path('/workspace/labs/probe-hub/labs/probe-hub')
sys.path.insert(0,str(probe_lab/'bringup/update'))
from upload import Control,bridge,check,fields,idle,lock,node,probe
from link import run
from target import job, target_image, WATCHDOG
rig=json.loads((b/'rig.json').read_text())
sn=rig['probe']['uid']
alpha,bravo,charlie=(rig['installed'][k]['uid'] for k in 'ABC')
watch=Path('/tmp/minimidi-watch-20261219')
rounds='/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py'
devices=Path('/sys/bus/usb/devices')
def guard():
    check(not os.path.lexists(watch/'STOP'),'STOP')
def authorize():
    guard()
    claim=os.environ.get('R102_CLAIM','')
    state=subprocess.check_output([sys.executable,rounds,'status'],text=True)
    check(bool(re.fullmatch('[a-f0-9]{12}',claim)) and
          f'Active R102 by usb-descriptors ({claim})' in state.splitlines(),'Expected assigned R102')
    panel()
    guard()
def pause(sec):
    end=time.monotonic()+sec
    while time.monotonic()<end:
        guard()
        time.sleep(min(.04,max(0,end-time.monotonic())))
def attr(path,key):
    return (devices/path/key).read_text().strip()
def match(path,serial,vid,pid):
    check(tuple(attr(path,k) for k in ('serial','idVendor','idProduct','authorized'))==
          (serial,vid,pid,'1'),f'Unexpected {path}')
def panel():
    match('7-1',sn,'2e8a','000c')
    match('3-1',charlie,'2e8a','000a')
    check(probe(sn).path=='7-1','Probe moved')
def ask(port,line,cleanup=False):
    if not cleanup: guard()
    port.write((line+'\n').encode())
    raw=port.read_until(size=540)
    check(raw.endswith(b'\n'),f'No complete reply for {line}: {raw[:100]!r}')
    reply=raw.decode('ascii').strip()
    check(reply and not reply.startswith('ERR'),f'{line} failed {reply}')
    return reply
def pairs(text):
    return dict(word.split('=',1) for word in text.split() if '=' in word)
def expect(text,**kwargs):
    f=pairs(text)
    for k,v in kwargs.items():
        check(f.get(k)==str(v),f'{k} expected {v} in {text!r}')
    return f
@contextmanager
def bravo_port(build='R102B'):
    panel()
    with bridge(sn,1,bravo) as p:
        p.write(b'\n');time.sleep(.04);p.reset_input_buffer()
        q=ask(p,'id')
        expect(q,uid=bravo,via='uart',chip='RP2040',build=build)
        if build=='R102B': expect(q,audio_oe=0)
        print(q,flush=True)
        yield p
def digest(file):
    return hashlib.sha256(file.read_bytes()).hexdigest()
def image(role):
    path=b/role/f'{role}.uf2'
    start,family,end={'alpha':(0x20000000,0xe48bff59,0x20080000),
                      'bravo':(0x10000000,0xe48bff56,0x10010000)}[role]
    h=path.read_bytes()
    check(len(h)>0 and not len(h)%512,'Size')
    data=b''
    for i in range(len(h)//512):
        blk=h[i*512:(i+1)*512]
        head=struct.unpack_from('<8I',blk)
        check(head==(0xa324655,0x9e5d5157,0x2000,start+i*256,256,i,len(h)//512,family)
              and struct.unpack_from('<I',blk,508)[0]==0xab16f30 and head[3]+256<=end,'UF2 layout')
        data+=blk[32:288]
    binfile=path.with_suffix('.bin').read_bytes()
    check(data==binfile.ljust(len(data),b'\0'),'Image and binary differ')
    check((alpha if role=='alpha' else bravo).encode() in data,'Missing target identity')
    print(role,len(data),'bytes',digest(path),flush=True)
    return path

class Debug:
    def __init__(self,fd,device):
        self.fd=fd
        self.device=device
    def call(self,script):
        check(probe(sn)==self.device,'Probe reconnected')
        args=['openocd','-f','interface/cmsis-dap.cfg','-c',
              f'adapter serial {sn}; cmsis_dap_backend usb_bulk; cmsis_dap_usb interface 0; cmsis_dap_vid_pid 0x2e8a 0x000c',
              '-f','target/rp2040.cfg','-c','adapter speed 1000; tcl_port disabled; telnet_port disabled; gdb_port disabled',
              '-c','init; '+script+'; echo R102_DONE; shutdown']
        out=run(args,self.fd,13)
        check('R102_DONE' in out and 'Error:' not in out,out[-1100:])
    def live(self,location):
        with tempfile.TemporaryDirectory() as tmp:
            t=Path(tmp)
            self.call(f'targets rp2040.core0; dump_image {t}/chip 0x40000000 4; dump_image {t}/cpu 0xe000ed00 4; '
                      f'dump_image {t}/live {location} 32; sleep 40; dump_image {t}/again {location} 32')
            chip,cpu=[int.from_bytes((t/f).read_bytes(),'little') for f in ('chip','cpu')]
            check(chip==0x20002927 and cpu==0x410cc601,'Wrong P1 chip')
            uptimes=[]
            for name in ('live','again'):
                raw=(t/name).read_bytes()
                magic,ms=struct.unpack_from('<II',raw)
                check(magic==0x4c494e4b and raw[16:32].decode()==bravo,'Wrong live identity')
                uptimes.append(ms)
            check(uptimes[1]>uptimes[0],'P1 not advancing')
            print(f'P1 SWD {chip:08x} CPU {cpu:08x} UID matched, ms {uptimes}',flush=True)
@contextmanager
def debug():
    guard()
    dev=probe(sn)
    with lock(sn) as fd,lock(sn,2),node(dev,0) as port:
        c=Control(dev,2)
        c.port=port
        time.sleep(.1);port.reset_input_buffer()
        def query(line): return fields(c.ask(line))
        expect(c.ask('INFO'),serial=sn,profile='four',proto=2)
        idle(query)
        a=query(f'ATTACH 1 SWD {bravo}')
        selected=False
        try:
            check(a['uid']==bravo and a['slot']=='1' and a['mode']=='SWD','Attachment')
            guard()
            c.ask('SELECT 1 '+a['generation'])
            selected=True
            check(query('STATUS')['slot']=='1','P1 not selected')
            yield Debug(fd,dev)
        finally:
            if selected: c.ask('DESELECT')
            c.ask('DETACH 1')
            idle(query)
            print('P1 released, probe idle',flush=True)
def commission(write=False):
    path=image('bravo')
    old=probe_lab/'build/r95/observer/observe.uf2'
    original=json.loads(subprocess.check_output(['git','show','70a041285976:labs/probe-hub/r95/handoff.json']))
    check(digest(old)==original['installed']['B']['sha256'],'Wrong observer image')
    check(digest(probe_lab/'host/rp2040-agent.bin')=='2db7eb1d134078948f2350501e3060de32061feb90b7b7d763b36bbe46f6d13b','Wrong P1 helper')
    with bravo_port('R95net'): pass
    with debug() as d:
        d.live('0x20001ed4')
        if write:
            blob=target_image(path)
            check(len(blob)<=65536 and len(blob)%4096==0,'P1 flash extent')
            guard()
            try:
                check(job(d)==bravo,'Flash UID mismatch')
                guard()
                print('P1 flash UID matched. Programming Bravo only.',flush=True)
                check(job(d,bravo,0,blob)==bravo,'Verify')
                print('Readback exact',len(blob),flush=True)
            finally:
                d.call(WATCHDOG)
    if write:
        pause(.8)
        with bravo_port() as p:
            state=ask(p,'stat')
            expect(state,running=0,tx=0,audio_oe=0)
            print(state)
if __name__=='__main__':
    if sys.argv[1:]==['check']:
        image('bravo');image('alpha')
    elif sys.argv[1:] in (['identity'],['install-bravo']):
        authorize()
        commission(sys.argv[1]=='install-bravo')
    else: raise SystemExit('Choose check, identity or install-bravo')
