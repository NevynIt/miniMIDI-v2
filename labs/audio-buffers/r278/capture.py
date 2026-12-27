"""One R278 paired capture adapted from R280."""
from routes import r, guard, consoles
import post, time, subprocess, struct, json, sys
from pathlib import Path
from time import monotonic as now
dest=Path(sys.argv[1])
assert not dest.exists()
state={}
images={}
for s,name,b in [(4,'c',0x20018000),(2,'a',0x2007f000)]:
    path=Path('build')/name
    sy={row[2]:int(row[0],16) for l in subprocess.check_output(['arm-none-eabi-nm',path.with_suffix('.elf')],text=True).splitlines() if len(row:=l.split())==3}
    image=bytearray(4096)
    code=path.with_suffix('.bin').read_bytes()
    off=800 if s==2 else 1024
    assert off+len(code)<(2304 if s==2 else 2816)
    image[off:off+len(code)]=code
    if s==4:
        struct.pack_into('<48I',image,2816,b+4096,*([sy['park']|1]*47))
    image[3520:]=bytes([0xa5])*576
    images[s]=(b,sy,image)
def check(p):
    a=p.s==2
    if a:
        assert p.mem(0x2007bcd0)==0 and p.mem(0x2001a9f4)==0
        assert not any(p.mem(0x50000000+i) for i in [0,4,8,12])
        assert not any(p.mem(0x50000000+i)&1 for i in [0x400,0x404,0x414,0x424,0x434])
        assert p.mem(0x50300168)==0
    assert p.mem(0xe000ed08)==0x20000000
    assert not p.mem(0xe000e010)&7 and p.mem(0xe000ed28)==p.mem(0xe000ed2c)==0
    assert all(p.mem((0x40028004 if a else 0x40014004)+8*i)==31 for i in (4,5,8,9))
    assert all(p.mem((0x40038004 if a else 0x4001c004)+4*i)==(0x116 if a else 0x56) for i in (4,5,8,9))
    assert not p.mem(0x50300000)
    assert not any(p.mem(0x50300048+4*i) for i in range(6))
    assert p.mem(0x5030000c)==0
def launch(s):
    b,sy,image=images[s]
    with r.route(s) as p:
        check(p)
        assert not p.mem(r.DH)&0x20003
        assert p.mem(0x400d8000 if s==2 else 0x40058000)&0x2000000
        r.write(p,r.DH,0xa05f0003)
        try:
            ctx={i:r.core(p,i) for i in [*range(17),20]+([28] if s==2 else [])}
            assert ctx[16]&511==0 and ctx[20]&0x3000000==0
            saved=r.memory(p,b,4096)
            state[s]=(ctx,saved)
            t=now()
            r.memory(p,b,4096,image)
            assert r.memory(p,b,4096)==image
            print('copy+verify',s,now()-t,flush=True)
            for i,v in ([(28,b+3520)] if s==2 else [])+[(20,ctx[20]|1),(13,b+4096),(16,0x1000000),(15,sy['start'])]:
                r.core(p,i,v)
                assert r.core(p,i)==v
        except:
            if s in state: restore(p)
            else:
                r.write(p,r.DH,0xa05f0001)
                r.write(p,r.DH,0xa05f0000)
            raise
        r.write(p,r.DH,0xa05f0001)
        r.write(p,r.DH,0xa05f0000)
        print('released',s,now(),flush=True)
def restore(p):
    s=p.s
    b,sy,image=images[s]
    ctx,saved=state.pop(s)
    r.memory(p,b,4096,saved)
    for i in [*range(13),14,15,16,13]+([28] if s==2 else [])+[20]:
        r.core(p,i,ctx[i])
    assert r.memory(p,b,4096)==saved and all(r.core(p,i)==v for i,v in ctx.items())
    r.write(p,0xe000ed30,3)
    r.write(p,r.DH,0xa05f0001)
    r.write(p,r.DH,0xa05f0000)
    print('restored',s,now(),flush=True)
def collect(s):
    b,sy,image=images[s]
    with r.route(s) as p:
        limit=now()+1.6
        while p.mem(b+3456)!=0x1234:
            if now()>limit: raise RuntimeError('missing completion')
        r.write(p,r.DH,0xa05f0003)
        assert r.core(p,15)==sy["park"] and r.core(p,16)&511==0 and p.mem(0xe000ed08)==0x20000000
        try:
            out=r.memory(p,b,4096)
            check(p)
            data=dict(diag=struct.unpack_from('<12I',out,3456),stack=4096-next(i for i in range(3520,4096) if out[i]!=165))
            data["cycles"]=struct.unpack_from("<128I",out)
            if s==2:data['pcm']=struct.unpack_from('<512h',out,2304)
            print(s,data['diag'],data['stack'])
            return data
        finally: restore(p)
guard()
consoles()
for slot in (2,4):
    with r.route(slot) as p: check(p)
record={}
try:
    launch(4)
    launch(2)
    time.sleep(.90)
finally:
    r.Dap.identify=post.identify
    try:
        if 4 in state: record['C']=collect(4)
    finally:
        if 2 in state: record['A']=collect(2)
dest.write_text(json.dumps(record))
