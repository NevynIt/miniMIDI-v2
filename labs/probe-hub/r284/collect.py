"""R284 only. Reuse R275 context and temporary arena checks."""
from bench import preflight,guard
from peer import r,peer
from routes import guard
import time,struct,subprocess,json,sys
from pathlib import Path
from image import make,B
from safety import guarded,validate
def halt(p):
    assert not p.mem(r.DH)&0x20003 and not p.mem(0xe000ed30)
    assert p.mem(0x400d8000)&0x2000000
    r.write(p,r.DH,0xa05f0003)
    assert p.mem(r.DH)&0x20000

def resume(p):
    r.write(p,0xe000ed30,3)
    r.write(p,r.DH,0xa05f0001)
    r.write(p,r.DH,0xa05f0000)
    assert not p.mem(r.DH)&0x20003

def reset(p):
    # R110 mode zero watchdog reboot. DAP can drop during trigger.
    assert p.s==2
    for addr,v in [(0x400d800c,0x41504310),(0x400d801c,0),(0x400da000,1<<31)]:
        p.reg(5,addr)
        p.reg(13,v)
        if v!=1<<31: assert p.mem(addr)==v

def context(p):
    regs={i:r.core(p,i) for i in [*range(17),20,28]}
    assert regs[16]&511==0 and regs[20]&0x03fffffe==0,regs
    return regs

def restore(p,regs):
    for i,x in regs.items():
        r.core(p,i,x)
    assert all(r.core(p,i)==x for i,x in regs.items())

def check(p):
    assert p.mem(0x2007bcd0)==0
    assert [p.mem(i) for i in (0x40050000,0x40050008,0x4005000c,0x4001003c,0x40010040,0x40010044)]==[0x80000001,120,0x52000,1,65536,2]
    assert p.mem(0x40068000)==0
    assert all(p.mem(0x50000000+i)==0 for i in (0,4,8,12,64,68,72,76,0x404,0x414,0x424,0x434))
    assert p.mem(0x50000400)&3==0
    assert p.mem(0xe000ed08)==0x20000000 and not p.mem(0xe000ed04)&0x94000000
    assert p.mem(0xe000e100)==0x4008 and p.mem(0xe000e104)==0 and not p.mem(0xe000e200)&1024
    assert not p.mem(0xe000e010)&7
    return p.mem(0xe000e014)

def trial(p,blob,sy,sym,active,stress):
    guard()
    struct.pack_into('<IIII',blob,3328,B+3424,0,B+3476,int(stress))
    digest=__import__('hashlib').sha256(blob).hexdigest()
    if not stress: assert digest==json.load(open('report.json'))['sha256']
    state={}
    def run():
        halt(p)
        with peer(p):
            halt(p)
            state['peer']=context(p)
        state['reload']=check(p)
        state['main']=context(p)
        state['orig']=r.memory(p,B,4096)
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
        if active:
            with peer(p):
                r.write(p,r.DH,0xa05f000b)
                assert p.mem(r.DH)&0x20000 and not r.core(p,16)&511
                assert sy['peer']<=r.core(p,15)<sy['irq']
        r.write(p,0xe000e010,0)
        out=r.memory(p,B,4096)
        validate(r.core(p,15),r.core(p,16)&511,p.mem(0xe000ed28),p.mem(0xe000ed2c),out,blob)
        check(p)
        return out,elapsed
    def normal():
        r.write(p,0xe000e014,state['reload'])
        r.write(p,0xe000e018,0)
        r.memory(p,B,4096,state['orig'])
        restore(p,state['main'])
        assert r.memory(p,B,4096)==state['orig']
        check(p)
        with peer(p):
            if active:
                restore(p,state['peer'])
                r.write(p,r.DH,0xa05f0003)
            resume(p)
        resume(p)
    out,elapsed=guarded(run,normal,lambda:reset(p))
    depth=4096-next(i for i in range(3584,4096) if out[i])
    print("changed depth",depth)
    assert depth<=448
    assert struct.unpack_from('<I',out,348)==(1,)
    assert struct.unpack_from('<3I',out,380)==(32,2048,1)
    info=struct.unpack_from('<16I',out,3328)
    rows=list(struct.iter_unpack('<8I',out[2048:3072]))
    assert info[4]==32*stress and not info[5] and bool(info[7])==active
    return dict(sha256=digest,rows=rows,depth=depth,info=info,elapsedNs=elapsed,last=struct.unpack_from('<32i',out,648))

if __name__=='__main__':
    args=make()
    assert args[0]==Path('corrected.bin').read_bytes()
    if sys.argv[1]=='image':
        Path('build/payload.bin').write_bytes(args[0])
        sys.exit()
    active,stress={'idle':(False,False),'peer':(True,False),'mixed':(True,True)}[sys.argv[1]]
    assert Path('build/payload.bin').read_bytes()==args[0]
    target=Path(sys.argv[1]+'.json')
    assert not target.exists()
    with r.route(2) as p:
        preflight(p)
        if p.mem(0xe000ed30)==1 and p.mem(0xe000ed28)==p.mem(0xe000ed2c)==0:r.write(p,0xe000ed30,1)
        data=trial(p,*args,active,stress)
        print(data['rows'][16])
        target.write_text(json.dumps(data,indent=1)+'\n')
