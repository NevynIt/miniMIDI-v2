"""Directed checks and installs only while this round owns R9."""
from bench import *
import struct, tempfile
art=b/'alpha.uf2'
pack=b/'atlas.bin'
def base():
    with bravo_port() as p: expect(ask(p,'stat'),running=0,audio_oe=0,cut=0)
def image(sha):
    check(r.digest(art)==sha,'image digest')
    h=art.read_bytes()
    n=len(h)//512-1
    check(len(h)%512==0 and 1<n<2048,'size')
    for i in range(-1,n):
        expected=(0xa000,0x10ffff00,256,0,2,0xe48bff57) if i<0 else (0x2000,0x10000000+i*256,256,i,n,0xe48bff59)
        at=(i+1)*512
        check(struct.unpack_from('<8I',h,at)==(0xa324655,0x9e5d5157,*expected)
              and struct.unpack_from('<I',h,at+508)==(0xab16f30,),'range')
def msg(a,cmd):
    q=ask(a,cmd);print(q,flush=True);return q
def standby(a):
    expect(msg(a,'id'),uid=alpha,via='usb',build='R133A',chip='RP2350B',audio_oe=0,sd_oe=0,mhz=144)
    expect(msg(a,'panic'),mode=0,alt=0,mute=1)
    pause(.06)
    expect(msg(a,'tour'),tail=0)
def rom():
    enter()
    q=directed('info','-d')
    check('16384K' in q and 'QFN80' in q and alpha.lower() in q,'wrong board')
def reboot():
    print(directed('reboot','-a'))
    with desk('R133') as a: standby(a)
def install(origin,sha):
    image(sha)
    check(r.digest(pack)=='387e175231a9b96d6c02cc50e9f3a3fbd0bdb027b7a40998037d21a1e7c8b13b','pack digest')
    if origin=='136':
        base()
        park(True)
    elif origin=='133':
        with desk('R133') as a:
            standby(a);guard();a.write(b'BOOTSEL\n')
    else:check(origin=='rom','origin')
    rom()
    with tempfile.TemporaryDirectory() as t:
        path=Path(t)/'check.bin'
        directed('save','-r','0x10400000','0x10415000',path)
        blob=path.read_bytes()
        check(len(blob)==0x15000,'range')
        data=pack.read_bytes()
        if blob==b'\xff'*len(blob):
            print('empty data slot',flush=True)
            print(directed('load','-v',pack,'-t','bin','-o','0x10400000')[-100:])
        elif blob[:len(data)]!=data:
            print('slot occupied, skip flash data')
        else: print('pack already present')
    image(sha)
    print(directed('load','-v',art)[-100:])
    print(directed('verify',art)[-100:])
    reboot()

def verify():
    with desk('R133') as a:
        standby(a);guard();a.write(b'BOOTSEL\n')
    rom()
    print(directed('verify',art)[-96:])
    reboot()
def send(args):
    with desk('R133') as a:
        expect(ask(a,'id'),build='R133A')
        for cmd in args:
            if cmd.startswith('@'):pause(float(cmd[1:]))
            elif cmd=='map':
                a.timeout=.12
                guard();a.write(b'map\n')
                deadline=time.monotonic()+59
                buf=b''
                while time.monotonic()<deadline and not buf.endswith(b'\n'):
                    guard();buf+=a.read_until()
                print(buf.decode(),flush=True)
                expect(buf.decode(),ok=1);a.timeout=3
            else: msg(a,cmd)
if __name__=='__main__':
    lease()
    action=sys.argv[1]
    if action=='install':install(*sys.argv[2:])
    elif action=='verify':verify()
    elif action=='send':send(sys.argv[2:])
