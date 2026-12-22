"""Private operator traces, MIDI messages only, never send a sample from the PC."""
from bench import *
def midi(message,cable=0):
    guard()
    match('5-1',alpha,'2e8a','0009')
    roots=list(devices.glob('5-1:*/sound/card*/midiC*D0'))
    check(len(roots)==1,'native MIDI')
    path=roots[0]
    dev=Path('/dev/snd')/path.name
    check(dev.is_char_device() and dev.stat().st_rdev==os.makedev(*map(int,(path/'dev').read_text().split(':'))),'device path')
    card=int(path.parent.name[4:])
    subprocess.run(['amidi','-p',f'hw:{card},0,{cable}','-S',message],check=True,timeout=1)
def take(p,seq):
    for cmd in seq:
        if cmd.startswith('@'): pause(float(cmd[1:]))
        elif cmd[0] in ('+','-'): midi(cmd[1:],int(cmd[0]=='-'))
        else: print(ask(p,cmd))
if __name__=='__main__':
    authorize()
    with desk() as p:
        try:take(p,sys.argv[1:])
        finally:
            p.write(b'panic\n')
            p.read_until()
