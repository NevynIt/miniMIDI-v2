"""Supervised R44 only. Keep the primary guard, lock and identity-gated agent."""
from pathlib import Path
import contextlib, os, signal, sys, tempfile, time
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'r73'))
from experiment import frame,receipt
from physical import before,candidate,sha,check,IDS,g,interrupt,peer,witness,restore,SILENT,target
from run import program, LEDGER
import subprocess
claim='7dee1f09f897'
images={i:root/'build'/('ABC'[i-1]+'.bin') for i in (1,2,3)}
upper=(root/'build/upper.bin').read_bytes()
top=0x174000
image=sha(candidate)
def live():
    g.gate()
    state=subprocess.check_output(['python3',LEDGER,'status'],text=True)
    check(f'Active R44 by stack-boot ({claim})' in state.splitlines(),'claim')
    g.gate()

def pins():
    for i,f in images.items():
        check(sha(f.read_bytes())==('35b342b67729fd834108429e87d9e9ffda0f5f003f4394b1ffbc3f373465af52' if i==1 else
        '137fbf6e1a011675fe24b8160f949276c34478b0d1df1f2ae1d5ff71290688fd') and g.BOARDS[i][2]==IDS[i-1],'build pin')
    check(sha(upper)=='526b52947a3ddbbeef48da0862f5979b3c92962b77b0c0a52e4448e6ae0b8700','upper pin')

def read(d,fd,i,off,size):
    with tempfile.TemporaryDirectory(dir='/dev/shm') as tmp,target.Route(d,fd,90,i).owned() as r:
        out=bytearray()
        for k in range(0,size,65536):
            g.gate()
            n=min(size-k,65536)
            r.call(f'dump_image {tmp}/{k} {0x10000000+off+k:#x} {n}')
            out.extend(Path(tmp,str(k)).read_bytes())
        check(len(out)==size,'short dump')
        return bytes(out)

def write_high(d,fd,i,data):
    check(len(data)==len(upper) and top+len(data)<0x1f0000,'upper bounds')
    with target.Route(d,fd,30,i).owned() as r:
        check(target.job(r)==IDS[i-1],'upper UID')
        for k in range(0,len(data),65536):
            g.gate()
            target.job(r,IDS[i-1],top+k,data[k:k+65536])
        print(g.utc(),'verified upper',i,sha(data))

def lanes(d,fd):
    for i in images:
        data=read(d,fd,i,0x40014020-0x10000000,48)
        check(not any(data[j]&32 for j in range(1,48,8)),'GP4..9 driven')
        print(g.utc(),i,'GP4..9 idle')

def saved(d,fd):
    buf=read(d,fd,1,0x7000,4096)
    check(buf==bytes([67])*256+b'\xff'*3840,'data sector')
    print(g.utc(),'saved sector',sha(buf))

def ms(t):
    return round((time.monotonic()-t)*1000,2)

class Console:
    def __init__(self,a,b=None):
        self.a=a
        self.b=b
        self.start=time.monotonic()
        self.a.timeout=.10
        self.sync()
        self.seq=0
        self.details=[]
    def sync(self):
        self.a.reset_input_buffer()
        self.a.write(b'\x1d')
    def send(self,s,want=None):
        g.gate()
        t=time.monotonic()
        self.a.write((s+'\n').encode())
        buf=b''
        while ms(t)<7000:
            g.gate()
            buf+=self.a.read_until(size=200)
            if not buf.endswith(b'\n'):
                check(len(buf)<200,'overlong')
                continue
            result=buf.decode().strip()
            if result.startswith('@'):
                self.details.append(result)
                print('DETAIL',result)
                buf=b''
                continue
            print(ms(self.start),s,ms(t),result)
            check(want is None or result==want,'expected '+str(want))
            return result
        raise TimeoutError(s)
    def state(self,prefix):
        v=self.send(':state')
        check(v.startswith(prefix+' heap 0 peak '),'state')
    def uart(self,i):
        g.gate()
        self.seq+=1
        data=frame(self.seq,f'D{i:03}')
        t=time.monotonic()
        self.b.reset_input_buffer()
        check(self.b.write(data)==len(data),'short write')
        buf=b''
        while len(buf)<60 and ms(t)<1300:
            g.gate()
            buf+=self.b.read(60-len(buf))
        answer=receipt(buf,self.seq,False)
        val=answer[1] if answer else 'NO REPLY'
        print(ms(self.start),f'UART{i:03}',ms(t),val)
        return val
    def sector(self,i):
        return self.uart(i) if self.mode=='U' else self.send(f':sector {i:03}')
    def transfer(self,first,end):
        t=time.monotonic()
        for i in range(first,end):
            if i%16==0: self.send(':C',witness)
            for attempt in range(3):
                val=self.sector(i)
                if val=='ACK' or (attempt and val=='DUP'):break
                check(self.mode!='T' and val in ('NO WRITE','NO REPLY'),'sector receipt')
                time.sleep(.15)
            else: raise TimeoutError('sector retry')
        print('TRANSFER',first,end,ms(t),'ms')
    def boot(self,cmd,status):
        t=time.monotonic()
        self.send(cmd,'SENT')
        time.sleep(.045)
        while ms(t)<12000:
            val=self.send(':B')
            if val not in ('NO REPLY','NO WRITE'):
                check(val==peer+status,'boot identity or result')
                print('BOOT',status,ms(t),'ms')
                self.send(':C',witness)
                return
            time.sleep(.025)
        raise TimeoutError('boot')
    def launch(self,trial,status):
        self.send(':verify','VERIFIED')
        self.send("mm.activate('B')",'LUA ERROR')
        self.send(':activate B wrong','DENIED')
        cmd=f':activate B {IDS[1]} sampler {self.mode} {trial} {image}'
        print(g.utc(),'WAIT LOCAL',cmd)
        t=time.monotonic()
        path=root/'build/terminal'
        while ms(t)<95000:
            g.gate()
            if path.exists():
                typed=path.read_text().strip()
                path.unlink()
                check(typed==cmd,'terminal did not confirm')
                print('LOCAL WAIT',ms(t),'ms')
                self.boot(typed,status)
                return
            time.sleep(.10)
        raise TimeoutError('local activation')
    def exercise(self,mode):
        self.mode=mode
        print(g.utc(),'BEGIN',mode)
        self.send(':id','A '+IDS[0])
        self.send(':B',peer+'ORIGINAL')
        self.send(':C',witness)
        route={'U':'uart','T':'tdm','I':'i2c'}[mode]
        self.send(f"mm.update('B','sampler','{route}')",'READY')
        check(self.details==[f'@B {IDS[1]} sampler {mode} {image}'],'selection')
        self.send(f':activate B {IDS[1]} sampler {mode} F {image}','DENIED')
        self.transfer(0,352)
        self.boot(':reset','ORIGINAL')
        check(self.sector(352)=='DENIED','stale continuation')
        self.send(':resume','RESUMED 352')
        self.transfer(352,356)
        self.launch('F','ROLLBACK_WDT')
        self.launch('G','SAMPLER CONFIRMED')
        for j in range(2):
            self.send(':mix48','MIX 6b8e2237')
            self.send(':mix60','MIX 604f4e8d')
            if not j: self.boot(':reset','SAMPLER CONFIRMED')
        self.send(':C',witness)
        print(g.utc(),'END',mode)

def data_test(d,fd):
    with g.Control(d,2) as c,g.bridge(d,c,1) as a:
        x=Console(a)
        x.send(':id','A '+IDS[0])
        x.state('note 60 play 0 saved 255')
        x.send("mm.update('C','sampler','tdm')",'LUA ERROR')
        x.send("mm.update('B','unknown','tdm')",'LUA ERROR')
        x.send("mm.update('B','sampler','usb')",'LUA ERROR')
        x.send("mm.write(60+7)",'WROTE')
        x.state('note 60 play 0 saved 67')
    saved(d,fd)
    with g.Control(d,2) as c,g.bridge(d,c,1) as a:
        x=Console(a)
        x.send("mm.load('demo')",'OK')
        x.state('note 64 play 0 saved 67')
        x.send("mm.edit(72); mm.play()",'OK')
        x.state('note 72 play 1 saved 67')
        x.send("mm.stop()",'OK')
        x.send("mm.save()",'NO SD BACKEND')
        x.state('note 72 play 0 saved 67')
        a.write(b':restart\n')
        time.sleep(.65)
        x.sync()
        x.state('note 60 play 0 saved 67')
    saved(d,fd)

def audit(d,fd,mode):
    check(read(d,fd,2,65536,len(candidate))==candidate,'candidate mismatch')
    print(g.utc(),mode,'matched 1458176 bytes',image)
    for i,f in images.items():
        expected=bytearray(f.read_bytes())
        if i==1: expected[28672:28928]=bytes([67])*256
        if i==2: expected[40960:42496]=b''.join(bytes([x])*256 for x in (0x41,0x51,0x73,0x42,0x52,0x64))
        check(read(d,fd,i,0,49152)==expected,'base mismatch')
        print(g.utc(),mode,'verified base',i,sha(expected))
    saved(d,fd)

def main():
    live()
    pins()
    check(sys.argv[1:]==['--assigned',claim],'assignment')
    check(not (root/'build/terminal').exists(),'stale input')
    with g.lock(g.PROBE) as fd:
        d=g.choose(g.link.discover(),g.PROBE)
        g.exclusive(d)
        print(g.utc(),d,'exclusive operator absent')
        with g.Control(d,2) as c:
            g.idle(c)
            for s in ('STATUS','INFO','VERSION','PINS 1','PINS 2','PINS 3'): print(c.ask(s))
        g.inspect(d,fd)
        lanes(d,fd)
        originals={i:read(d,fd,i,top,len(upper)) for i in images}
        prior=read(d,fd,2,65536,len(candidate))
        check(sha(prior)==before,'B staging changed')
        print(g.utc(),'B window',sha(prior))
        backup=Path(tempfile.mkdtemp(prefix='r44-original-',dir='/dev/shm'))
        for i,buf in {0:prior,**originals}.items():
            (backup/str(i)).write_bytes(buf)
            check((backup/str(i)).read_bytes()==buf,'private copy')
            print(g.utc(),'prior',i,sha(buf))
        touched=[]
        dirty=False
        try:
            for i in (3,2,1):
                live()
                touched.append(i)
                write_high(d,fd,i,upper)
                program(d,fd,i,images[i])
            data_test(d,fd)
            for mode in 'TUI':
                live()
                with g.Control(d,2) as c:
                    g.idle(c)
                    with g.bridge(d,c,1) as a, (g.bridge(d,c,2) if mode=='U' else contextlib.nullcontext()) as b:
                        if b:
                            b.timeout=.1
                            b.write_timeout=1.5
                        dirty=True
                        Console(a,b).exercise(mode)
                audit(d,fd,mode)
                if mode!='I':
                    print(g.utc(),'restoring B between runs',mode)
                    restore(d,fd,prior)
                    dirty=False
                    program(d,fd,2,images[2])
            for i in images:
                check(read(d,fd,i,top,len(upper))==upper,'upper changed')
                print(g.utc(),'resident unchanged',i)
        finally:
            signal.signal(signal.SIGTERM,signal.SIG_IGN)
            signal.signal(signal.SIGINT,signal.SIG_IGN)
            g.cleaning=True
            failures=[]
            print(g.utc(),'CLEANUP')
            for i in reversed(touched):
                if i==2 and dirty:
                    try: restore(d,fd,prior)
                    except Exception as exc: failures.append(str(exc))
                try: write_high(d,fd,i,originals[i])
                except Exception as exc: failures.append(str(exc))
                try: program(d,fd,i,SILENT)
                except Exception as exc: failures.append(str(exc))
            print('RESTORE ERRORS',failures)
            time.sleep(4)
            g.inspect(d,fd)
            lanes(d,fd)
            with g.Control(d,2) as c: g.idle(c)
            check(not failures,'restoration failed')
            for path in backup.iterdir(): path.unlink()
            backup.rmdir()
            print(g.utc(),'verified silent handback')
    print(g.utc(),'released silent')

if __name__=='__main__':
    signal.signal(signal.SIGTERM,interrupt)
    main()
