"""R280 preflight. Adapted from R271 capture.py. Never enable an output."""
from routes import r
import struct,time
pins=(4,5,8,9)
def pads(s,high=None,restore=False):
    a=s==2
    base=0x2007f000 if a else 0x20018000
    pad=0x40038004 if a else 0x4001c004
    io=0x40028000 if a else 0x40014000
    default=0x116 if a else 0x56
    with r.route(s) as p:
        assert all(p.mem(io+8*i+4)==31 for i in pins)
        if a: assert p.mem(0x2007bcd0)==base
        with r.paused(p):
            ctx={i:r.core(p,i) for i in [*range(17),20]}
            assert ctx[16]&511==0 and ctx[20]&0x3000000==0
            saved=r.memory(p,base,16)
            # str r1,[r0]; str r2,[r0,#4]; str r3,[r0,#16]; str r4,[r0,#20]; bkpt
            code=struct.pack('<8H',0x6001,0x6042,0x6103,0x6144,0xbe00,0,0,0)
            try:
                r.memory(p,base,16,code)
                assert r.memory(p,base,16)==code
                values=[default if restore else (0x98 if high==i else 0x96 if a else 0xd2) for i in pins]
                r.write(p,r.DH,0xa05f000b)
                for i,v in enumerate([pad+16,*values]):
                    r.core(p,i,v)
                    assert r.core(p,i)==v
                r.core(p,16,0x1000000)
                r.core(p,15,base)
                assert r.core(p,15)==base
                r.write(p,r.DH,0xa05f0009)
                time.sleep(.002)
                assert p.mem(r.DH)&0x20000 and r.core(p,15)==base+8
                assert [p.mem(pad+4*i) for i in pins]==values
            finally:
                r.write(p,r.DH,0xa05f000b)
                r.memory(p,base,16,saved)
                for i,v in ctx.items():
                    if i!=20:r.core(p,i,v)
                assert r.memory(p,base,16)==saved and all(r.core(p,i)==v for i,v in ctx.items())
        print('pads',s,values,'restored core')
def read():
    with r.route(4) as p:
        status=[p.mem(0x40014000+8*i) for i in pins]
        assert all(not x&0x2000 for x in status)
        return [int(bool(x&0x20000)) for x in status]
if __name__=='__main__':
    try:
        pads(4)
        for pin in (None,*pins,None):
            pads(2,pin)
            print('test',pin,read(),flush=True)
    finally:
        try:pads(2,restore=True)
        finally:pads(4,restore=True)
