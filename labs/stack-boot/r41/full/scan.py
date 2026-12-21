"""Read-only inventory of B sectors, without selecting another device."""
import sys
import hashlib
from pathlib import Path
import tempfile
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parent))
from run import g,live,target,check,IDS

def snapshot(d,fd,path):
    with target.Route(d,fd,90,2).owned() as r:
        for i in range(0,356,16):
            n=min(356-i,16)*4096
            r.call(f'dump_image {path}/{i} {0x10010000+i*4096:#x} {n}')
            g.gate()
    buf=b''.join((path/str(i)).read_bytes() for i in range(0,356,16))
    check(len(buf)==1458176,'dump length')
    print(g.utc(),'B window',len(buf),hashlib.sha256(buf).hexdigest())
    return buf

if __name__=='__main__':
    live()
    with g.lock(g.PROBE) as fd:
        d=g.choose(g.link.discover(),g.PROBE)
        g.exclusive(d)
        with g.Control(d,2) as c:
            g.idle(c)
        g.inspect(d,fd)
        with tempfile.TemporaryDirectory() as t:
            prev=snapshot(d,fd,Path(t))
            changed=[i for i in range(356) if prev[i*4096:(i+1)*4096]!=b'\xff'*4096]
            print('nonblank',len(changed),changed[:6],changed[-6:])
        with g.Control(d,2) as c:
            g.idle(c)
