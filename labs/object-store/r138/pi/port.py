"""Private operator helper. Import the pinned R137 board.py via PYTHONPATH."""
from pathlib import Path
import time,os,subprocess,re,hashlib
import board
from board import UID,ROOT,cmd,require,gate
def field(k):
    return (ROOT/k).read_text().strip()
def node(rom):
    gate()
    require(field('busnum')=='3' and (field('idVendor'),field('idProduct'))==
        (('2e8a','0003') if rom else ('cafe','4009')),'Unexpected device on assigned port')
    if not rom:
        require(field('serial')==UID,'Different running UID')
    return field('devnum')
def live():
    require(os.environ['PIZERO_ASSIGNMENT'].startswith('Active R138 by object-store ('),'R138 only')
    board.live()
    require(time.time()<1797913800,'Release deadline passed')
def wait(rom,previous):
    start=time.monotonic()
    while time.monotonic()-start<12:
        gate()
        try:
            if field('devnum')!=previous and field('idProduct')==('0003' if rom else '4009'):
                if not rom and not list(ROOT.parent.glob('3-3:1.0/tty/ttyACM*')):
                    time.sleep(.05)
                    continue
                time.sleep(.25)
                return node(rom)
        except FileNotFoundError:
            pass
        time.sleep(.075)
    raise RuntimeError('No matching re-enumeration on 3-3')
def identity(p,name):
    node(False)
    line=board.verify(p)
    require(line.endswith('build='+name),'Different application')
    require(cmd(p,'status')=='SD active=0 ready=0 oe=0','SD not idle')
    voice=cmd(p,'voice')
    require('frames=0 peak=0 busy=0' in voice,'Voice not clear')
    print(name,'identity matched, idle, voice empty')
def transition(name,rom):
    live()
    old=node(False)
    action='bootsel' if rom else 'reboot'
    with board.console() as p:
        identity(p,name)
        require(cmd(p,action)=='OK '+action+' '+UID,'No recovery acknowledgement')
    return wait(rom,old)
def tool(address,*args):
    live()
    require(node(True)==address,'ROM address changed')
    return subprocess.check_output(['picotool',*args,'--bus','3','--address',address],text=True,timeout=25)
def rom_identity(address):
    info=tool(address,'info','-a')
    if not ('RP2040' in info and re.search(r'(?i)flash id:\s*(?:0x)?'+UID+r'\b',info)):
        print(info)
        raise RuntimeError('Verify full flash chip ID before continuing')
    print('3-3 ROM device',address,'RP2040 flash identity matched')
def flash(old,name,uf2,digest):
    image=Path(uf2).resolve()
    def check():
        require(hashlib.sha256(image.read_bytes()).hexdigest()==digest,'Unexpected build')
    check()
    address=transition(old,True)
    rom_identity(address)
    check()
    print(tool(address,'load','-v',str(image)).splitlines()[-1])
    check()
    print(tool(address,'verify',str(image)).splitlines()[-1])
    tool(address,'reboot')
    wait(False,address)
    with board.console() as p:
        identity(p,name)
    print('Verified',name,digest)
def ask(p,text,timeout=60):
    node(False)
    prior=p.timeout
    p.timeout=.12
    res=bytearray()
    try:
        gate()
        p.write(text.encode('ascii')+b'\n')
        deadline=time.monotonic()+timeout
        while not res.endswith(b'\n'):
            gate()
            require(time.monotonic()<deadline and len(res)<1200,'Incomplete response')
            res.extend(p.read_until())
        return res.decode('ascii').strip()
    except BaseException:
        p.write(b'!')
        raise
    finally:
        p.timeout=prior
def params(line):
    return dict(word.split('=',1) for word in line.split() if '=' in word)
