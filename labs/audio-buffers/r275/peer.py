from routes import r
from contextlib import contextmanager
@contextmanager
def peer(p):
    assert p.s==2
    p.reg(8,0x4df0)
    try:
        assert p.reg(15)==0x34770008
        p.reg(8,0x4d00)
        csw,tar=p.reg(3),p.reg(7)
        try:
            p.reg(1,0x03800042)
            assert p.mem(0xe000ed00)==0x411fd210 and p.mem(0xd0000000)==1
            yield
        finally:
            p.reg(1,csw)
            p.reg(5,tar)
    finally:
        p.reg(8,0x2d00)
if __name__=='__main__':
    with r.route(2) as p:
        print("core",p.mem(0xd0000000))
        print("DMA", [hex(p.mem(0x50000000+i)) for i in [0,4,8,12,16,20,24,28,0x400,0x404,0x414,0x424,0x434]])
        print("bus",hex(p.mem(0x40068000)),hex(p.mem(0x40068004)))
        print("NVIC", [hex(p.mem(x)) for x in [0xe000e100,0xe000e104,0xe000ed04,0xe000ed08,0xe000ed1c,0xe000ed20]])
        with peer(p):
            print("peer dhcsr,dfsr,vtor",*[hex(p.mem(x)) for x in [r.DH,0xe000ed30,0xe000ed08]])
