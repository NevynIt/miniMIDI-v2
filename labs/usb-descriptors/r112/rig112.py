"""Directed R9 admission. The only load is a checked SRAM image on Alpha at 5-1."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'r102'))
import rig as r
from alpha import (alpha,attr,ask,check,guard,panel,devices,expect,serial,match,contextmanager,
    native,bravo_port,directed,digest,wait_path,pause,pairs,time,os,subprocess,watch,rounds)
from take import series
out=r.root/'build/r112'
def authorize():
    guard()
    state=subprocess.check_output([sys.executable,rounds,'status'],text=True).splitlines()
    claim=os.environ.get('R112_CLAIM','')
    check(r.re.fullmatch('[a-f0-9]{12}',claim) and
        f'Active R112 by usb-descriptors ({claim})' in state,'Expected R112')
    panel()
    for path in ('3-1','5-1','7-1'):
        check(attr(path,'power/runtime_status')=='active',f'Inactive {path}')
    check(time.gmtime()[:4]==(2026,12,22,0) or
        time.gmtime()[:3]==(2026,12,22) and time.gmtime()[3]<4,'Outside R112')
    guard()
def quiet():
    guard()
    check(not os.path.lexists(watch/'SILENT'),'SILENT')
@contextmanager
def desk():
    panel()
    wait_path('2e8a','0009')
    def target():match('5-1',alpha,'2e8a','0009')
    target()
    for _ in range(50):
        t=list(devices.glob('5-1:*/tty/ttyACM*'))
        if len(t)==1:
            path=Path('/dev/lab-serial')/t[0].name
            if path.is_char_device() and path.stat().st_rdev==os.makedev(*map(int,(t[0]/'dev').read_text().split(':'))):
                break
        pause(.05)
    else: raise RuntimeError('No confirmed Alpha tty')
    with serial.Serial(str(path),115200,timeout=.55,write_timeout=.2,exclusive=True) as p:
        target()
        pause(.1)
        p.reset_input_buffer()
        identity=ask(p,'id')
        expect(identity,uid=alpha,via='usb',build='R112A',chip='RP2350B',audio_oe=0,sd_oe=0)
        print(identity,flush=True)
        try:
            yield p
        except BaseException:
            p.write(b'\nkill\npaint 0\n')
            raise
def image(mode):
    check(mode in {'base','off','on'},'Variant')
    r.b=out/mode
    return r.image('alpha')
def load(mode,rom=False):
    ram=image(mode)
    flash=out/'r105.uf2'
    check(digest(flash)==r.rig['installed']['A']['sha256'],'R105 file mismatch')
    with bravo_port() as p:
        expect(ask(p,'stat'),running=0,audio_oe=0,cut=0)
    if not rom:
        with native(False) as p:
            quiet()
            p.write(b'BOOTSEL\n')
    wait_path('2e8a','000f')
    info=directed('info','-d')
    check('RP2350' in info,'Wrong chip')
    print('Alpha ROM matched',flush=True)
    print(directed('verify',flash)[-156:],flush=True)
    quiet()
    print(directed('load','-v','-x',ram)[-164:],flush=True)
    with desk() as a:
        expect(ask(a,'id'),host=0,variant=mode)
        print(ask(a,'start'),flush=True)
        pause(5)
        for cmd in ['tree','pool','node 7','node 1','node 2','node 3','rack','load']:
            print(ask(a,cmd),flush=True)
def ready(a):
    t=expect(ask(a,'tree'),configs=4,mounts=3,cables='2/2',joins=1,lost=0,audio_oe=0,sd_oe=0,sm='1110',dma7=1)
    expect(ask(a,'node 7'),hub=0,vid='2109',pid='2822')
    for i,(vid,pid) in enumerate([('8644','800b'),('001f','0b21'),('f00d','0096')],1):
        expect(ask(a,'node '+str(i)),hub=7,port=i,vid=vid,pid=pid,speed=0)
    return expect(ask(a,'rack'),hub=7,card=2,profile=15,drive=1,masked=0)
def finish():
    with desk() as a:
        expect(ask(a,'kill'),alt=0)
        ask(a,'paint 0')
        pause(.1)
        expect(ask(a,'iso'),mode=0,alt=0)
        with bravo_port() as p:
            ask(p,'stop')
            pause(.1)
            ask(p,'clear')
            print(ask(p,'stat'),flush=True)
        guard()
        a.write(b'REBOOT\n')
    with native(False): pass
if __name__=='__main__':
    args=sys.argv[1:]
    if args[0]=='image':image(args[1])
    else:
        authorize()
        if args[0] in ('load','resume-rom'):load(args[1],args[0]=='resume-rom')
        elif args==['finish']:finish()
        elif args==['preload']:
            with desk() as a:
                ready(a)
                a.timeout=2.3
                print(ask(a,'preload'))
                print(ask(a,'rack'))
                print(ask(a,'tree'))
        elif args==['inspect']:
            with desk() as a:
                for cmd in ['tree','pool','node 7','node 1','node 2','node 3','rack','load','iso','reads']:
                    print(ask(a,cmd))
        else: raise SystemExit('Unknown operation')
