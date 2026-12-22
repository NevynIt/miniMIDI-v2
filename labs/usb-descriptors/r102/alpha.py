"""R102 only. Directed RP2350B SRAM execution over Alpha's native USB."""
from rig import *
def wait_path(vid,pid):
    for _ in range(125):
        guard()
        try:
            if attr('5-1','idVendor')==vid and attr('5-1','idProduct')==pid:
                f=Path('/dev/bus/usb')/('%03d'%int(attr('5-1','busnum')))/('%03d'%int(attr('5-1','devnum')))
                if f.is_char_device():
                    return
        except (OSError,ValueError): pass
        pause(.06)
    raise RuntimeError(f'No Alpha {vid} {pid}')
@contextmanager
def native(diagnostic):
    panel()
    vid,pid=('2e8a','0009') if diagnostic else ('cafe','4052')
    wait_path(vid,pid)
    match('5-1',alpha,vid,pid)
    for _ in range(50):
        t=list(devices.glob('5-1:*/tty/ttyACM*'))
        if len(t)==1:
            path=Path('/dev/lab-serial')/t[0].name
            if path.is_char_device() and path.stat().st_rdev==os.makedev(*map(int,(t[0]/'dev').read_text().split(':'))):
                break
        pause(.05)
    else: raise RuntimeError('No confirmed Alpha tty')
    with serial.Serial(str(path),115200,timeout=.8,write_timeout=.4,exclusive=True) as p:
        match('5-1',alpha,vid,pid)
        pause(.10)
        p.reset_input_buffer()
        if diagnostic:
            identity=ask(p,'id')
            expect(identity,uid=alpha,via='usb',build='R102A',chip='RP2350B',audio_oe=0,sd_oe=0)
            print(identity,flush=True)
        else:
            status=ask(p,'INFO')
            check(status.startswith('APC Live R105 '),'Wrong installed player')
            expect(status,host=0,speaker=0,audio_oe=0,sd=0,playing=0)
            expect(ask(p,'HALO'),gates=0,voices=0,usb=0)
            check(ask(p,'PANIC')=='OK PANIC','Panic')
            pause(.08)
            status=ask(p,'STATS')
            halo=ask(p,'HALO')
            print(status,halo,sep='\n',flush=True)
            expect(status,playing=0,panic=1,host=0,speaker=0,audio_oe=0,sd=0)
            expect(halo,gates=0,voices=0,usb=0)
        yield p
def rom_address():
    check(attr('5-1','idVendor')=='2e8a' and attr('5-1','idProduct')=='000f','Wrong ROM')
    check(attr('5-1','serial').upper()==alpha,'ROM serial mismatch')
    return ['--bus',attr('5-1','busnum'),'--address',attr('5-1','devnum')]
def directed(*args):
    guard()
    address=rom_address()
    result=subprocess.run(['picotool',*args,*address],text=True,timeout=12,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    check(result.returncode==0,result.stdout[-340:])
    return result.stdout
def load():
    ram=image('alpha')
    flash=b/'r105.uf2'
    check(digest(flash)==rig['installed']['A']['sha256'],'R105 file mismatch')
    with native(False) as p:
        guard()
        p.write(b'BOOTSEL\n')
    wait_path('2e8a','000f')
    info=directed('info','-d')
    check('RP2350' in info,'Wrong chip')
    print('Alpha ROM matched',flush=True)
    print(directed('verify',flash)[-156:],flush=True)
    print(directed('load','-v','-x',ram)[-164:],flush=True)
    with native(True) as p: expect(ask(p,'id'),host=0)
def finish():
    with native(True) as p:
        guard()
        p.write(b'REBOOT\n')
    with native(False): pass
if __name__=='__main__':
    authorize()
    if sys.argv[1:]==['load']: load()
    elif sys.argv[1:]==['finish']: finish()
    elif sys.argv[1:]==['quiet']:
        with native(False): pass
    else: raise SystemExit('Choose load, finish or quiet')
