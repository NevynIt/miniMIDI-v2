"""Directed Alpha operator for the assigned R9 session. No automatic writes to storage."""
import sys
from pathlib import Path
base=Path(__file__).resolve().parents[1]
cache=base/'build/r136'
sys.path.insert(0,str(cache/'labs/usb-descriptors/r102'))
import rig as r
from alpha import native, directed, wait_path
from rig import ask,expect,check,guard,panel,match,alpha,attr,time,pause,devices,os,serial,contextmanager,subprocess,bravo_port
def authorize():
    guard()
    state=subprocess.check_output([sys.executable,r.rounds,'status'],text=True).splitlines()
    claim=os.environ['R110_CLAIM']
    check(f'Active R110 by apc-emulator ({claim})' in state,'Expected R110')
    panel()
    for path in ('3-1','5-1','7-1'):
        check(attr(path,'power/runtime_status')=='active',f'Inactive {path}')
    guard()
@contextmanager
def desk():
    wait_path('2e8a','0009')
    match('5-1',alpha,'2e8a','0009')
    for _ in range(50):
        t=list(devices.glob('5-1:*/tty/ttyACM*'))
        if len(t)==1:
            path=Path('/dev/lab-serial')/t[0].name
            if path.is_char_device() and path.stat().st_rdev==os.makedev(*map(int,(t[0]/'dev').read_text().split(':'))):
                break
        pause(.05)
    else: raise RuntimeError('No confirmed Alpha tty')
    with serial.Serial(str(path),115200,timeout=14,write_timeout=.3,exclusive=True) as p:
        match('5-1',alpha,'2e8a','0009')
        pause(.1);p.reset_input_buffer()
        ans=ask(p,'id')
        check(ans.startswith("R110 ") or " build=R133A rev=3 " in ans,"Wrong build "+ans)
        expect(ans,uid=alpha,audio_oe=0,sd_oe=0,mhz=144)
        yield p
if __name__=='__main__':
    authorize()
    with desk() as p:
        for cmd in sys.argv[1:]:
            if cmd.startswith('@'):pause(float(cmd[1:]))
            else: print(ask(p,cmd),flush=True)
