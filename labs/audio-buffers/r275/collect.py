"""Physical only within R275. R271 scratch/restore with AP1 peer control."""
from peer import r,peer
from routes import guard
import time,struct,subprocess,json,sys
from pathlib import Path
from profile import verify,payload

B=0x2007f000
def make():
    verify()
    data,sym,m=payload(2)
    ref=json.load(open('/mnt/data/Firmware/R271/profile.json'))['targets']['cortex-m33']
    assert ref['sha256']==m['sha256'] and m['case']==20
    assert [sym[k]-B for k in ('blocks213','state','port234','table','A')]==[348,380,353,776,520]
    prog=Path('build/load.bin').read_bytes()
    assert len(prog)<=832
    sy={row[2]:int(row[0],16) for line in subprocess.check_output(['arm-none-eabi-nm','build/load.elf'],text=True).splitlines() if len(row:=line.split())==3}
    blob=bytearray(data)
    blob[1024:1856]=prog.ljust(832,b'\0')
    struct.pack_into('<64I',blob,3072,B+4096,*[sy['irq']+1 if i==26 else sy['finish']+1 for i in range(1,64)])
    return blob,sy,sym

def context(p):
    regs={i:r.core(p,i) for i in [*range(17),20,28]}
    assert regs[16]&511==0 and regs[20]&0x03fffffe==0,regs
    return regs

def restore(p,regs):
    for i,x in regs.items():
        r.core(p,i,x)
    assert all(r.core(p,i)==x for i,x in regs.items())

def check(p):
    assert p.mem(0x2007bcd0)==B
    assert [p.mem(i) for i in (0x40050000,0x40050008,0x4005000c,0x4001003c,0x40010040,0x40010044)]==[0x80000001,120,0x52000,1,65536,2]
    assert p.mem(0x40068000)==0
    assert all(p.mem(0x50000000+i)==0 for i in (0,4,8,12,64,68,72,76,0x404,0x414,0x424,0x434))
    assert p.mem(0x50000400)&3==0
    assert p.mem(0xe000ed08)==0x20000000 and not p.mem(0xe000ed04)&0x94000000
    assert p.mem(0xe000e100)==0x400c and p.mem(0xe000e104)==0 and not p.mem(0xe000e200)&1024
    assert not p.mem(0xe000e010)&7
    return p.mem(0xe000e014)

def trial(p,blob,sy,sym,active,bank):
    guard()
    struct.pack_into('<III',blob,3328,B+3424,0,B+3472+4*bank)
    with r.paused(p):
        reload=check(p)
        main=context(p)
        orig=r.memory(p,B,4096)
        with peer(p):
            other=r.paused(p)
            other.__enter__()
        try:
            with peer(p):
                ctx=context(p)
            r.memory(p,B,4096,blob)
            assert r.memory(p,B,4096)==blob
            r.core(p,28,B+3584)
            r.core(p,13,B+4096)
            r.core(p,16,0x1000000)
            r.core(p,15,sy['start'])
            assert r.core(p,15)==sy['start'] and r.core(p,13)==B+4096
            r.write(p,0xe000e014,0xffffff)
            r.write(p,0xe000e018,0)
            r.write(p,0xe000e010,5)
            if active:
                with peer(p):
                    r.write(p,r.DH,0xa05f000b)
                    r.core(p,16,0x1000000)
                    r.core(p,15,sy['peer'])
                    assert r.core(p,15)==sy['peer']
                    r.write(p,r.DH,0xa05f0009)
            start=time.monotonic_ns()
            r.write(p,r.DH,0xa05f0001)
            while not p.mem(r.DH)&0x20000:
                assert time.monotonic_ns()-start<100000000
            elapsed=time.monotonic_ns()-start
            assert r.core(p,15)==sy['finish'],hex(r.core(p,15))
        finally:
            r.write(p,r.DH,0xa05f0003)
            with peer(p):
                try:
                    if active and 'ctx' in locals():
                        r.write(p,r.DH,0xa05f000b)
                        restore(p,ctx)
                        r.write(p,r.DH,0xa05f0003)
                finally:other.__exit__(None,None,None)
            r.write(p,0xe000e010,0)
            r.write(p,0xe000e014,reload)
            r.write(p,0xe000e018,0)
            out=r.memory(p,B,4096)
            r.memory(p,B,4096,orig)
            restore(p,main)
            assert r.memory(p,B,4096)==orig
            check(p)
    depth=4096-next(i for i in range(3584,4096) if out[i])
    print("changed depth",depth)
    assert depth<=448
    assert struct.unpack_from('<I',out,348)==(1,)
    assert struct.unpack_from('<3I',out,380)==(32,2048,1)
    assert struct.unpack_from('<64I',out,520)==(0,)*16+(3000,)*16+(0,)*32
    info=struct.unpack_from('<16I',out,3328)
    rows=list(struct.iter_unpack('<32I',out[2048:3072]))
    span=[[v>>16 for v in x] for x in rows]
    rows=[[v&65535 for v in x] for x in rows]
    print(active,bank,info[8:],[(max(x),max(y)) for x,y in zip(rows,span)],flush=True)
    assert info[4]==128 and not info[5] and bool(info[7])==active
    return dict(span=span,depth=depth,peer=active,bank=bank+4,info=info,elapsedNs=elapsed,rows=rows)
if __name__=='__main__':
    target=Path(sys.argv[1])
    assert not target.exists()
    params=make()
    with r.route(2) as p:
        if p.mem(0xe000ed30)==1 and p.mem(0xe000ed28)==p.mem(0xe000ed2c)==0:r.write(p,0xe000ed30,1)
        data=trial(p,*params,bool(int(sys.argv[2])),int(sys.argv[3]))
        target.write_text(json.dumps(data))
