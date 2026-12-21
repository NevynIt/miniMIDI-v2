"""One supervised large transfer. R41 only. No target USB."""
from scan import g, target, live, check, IDS, snapshot, here
from run import program, SILENT, interrupt
from pathlib import Path
import tempfile
import signal
import hashlib
import time
import sys
import os

def sha(buf):
    return hashlib.sha256(buf).hexdigest()

before='01aea396b79d0cb863e56dc20926253553292731f00f8954017e980bd05a6c87'
expected='83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934'
pins=['a2a8fec7749192f7ed2e507c807a81f078ee6a722403a10117582ea3269d5e46', 'ca88f384fbd14e968d9aa36d7884c447cebfd0972edb3e46036f4eaa82d8190c']
candidate=(here/'build/candidate.bin').read_bytes()
check(sha(candidate)==expected,'wrong image')
witness='C 5044187858B16B0C WITNESS'
peer='B 50447350C057631C '

def exercise(p,reconnect=False):
    p.timeout=.12
    start=time.monotonic()
    def elapsed(t):
        return round((time.monotonic()-t)*1000,2)

    def send(cmd):
        g.gate()
        t=time.monotonic()
        p.write((cmd+'\n').encode())
        buf=b''
        while not buf.endswith(b'\n') and elapsed(t)<8500:
            g.gate()
            buf+=p.read_until(size=100)
        check(buf.endswith(b'\n'),'no UART report for '+cmd)
        val=buf.decode().strip()
        print(elapsed(start),cmd,elapsed(t),val)
        return val

    def ask(cmd,want):
        check(send(cmd)==want,'expected '+want)

    def boot(cmd,want):
        t=time.monotonic()
        ask(cmd,'SENT')
        time.sleep(.045)
        attempts=0
        while elapsed(t)<15000:
            result=send('BS')
            if result not in ('NO WRITE','NO REPLY'):
                check(result==peer+want,'unexpected boot '+result)
                print('BOOT',cmd,want,elapsed(t),'ms',attempts,'misses')
                ask('CS',witness)
                return
            attempts+=1
            time.sleep(.025)
        raise TimeoutError('no boot')

    def transfer(first,end):
        t=time.monotonic()
        for i in range(first,end):
            if i%16==0:
                ask('CS',witness)
            for attempt in range(3):
                result=send(f'BD{i:03}')
                if result=='ACK' or (attempt and result=='DUP'):
                    break
                check(result in ('NO WRITE','NO REPLY'),'sector rejected')
            else:
                raise RuntimeError('retry limit')
        print('TRANSFER',first,end,elapsed(t),'ms')

    p.write(b'\n')
    ask('ID','A '+IDS[0])
    ask('CS',witness)
    if reconnect:
        ask('BS',peer+'ORIGINAL')
    else:
        ask('CB','REJECT PEER')
        ask('CD000','REJECT PEER')
        ask('CF','REJECT PEER')
        ask('BS',peer+'ORIGINAL')
        ask('BB','READY')
        transfer(0,352)
        boot('BR','ORIGINAL')
        ask('BD352','DENIED')
    ask('BP','RESUMED 352')
    transfer(352,356)
    ask('BH','VERIFIED')
    boot('BF','ROLLBACK_WDT')
    ask('BH','VERIFIED')
    boot('BG','SAMPLER CONFIRMED')
    for i in range(2):
        ask('BM','MIX 6b8e2237')
        ask('BN','MIX 604f4e8d')
        if not i:
            boot('BR','SAMPLER CONFIRMED')
    ask('BB','LOCKED')
    ask('CS',witness)

def restore(d,fd,buf):
    check(sha(buf)==before,'previous window')
    with target.Route(d,fd,30,2).owned() as r:
        check(target.job(r)==IDS[1],'restore B')
        for i in range(0,len(buf),65536):
            target.job(r,IDS[1],65536+i,buf[i:i+65536])
            print(g.utc(),'restored and read back',i,min(65536,len(buf)-i))
        # Keep B halted until its original boot span is restored.

def main():
    live()
    check(sys.argv[1:]==['--assigned','a32c13a0870a'],'claim argument')
    images={i:here/'build'/('ABC'[i-1]+'.bin') for i in (1,2,3)}
    for i,f in images.items():
        check(sha(f.read_bytes())==pins[int(i!=1)] and g.BOARDS[i][2]==IDS[i-1],'pin')
    def session(d,c,recovery):
        with g.bridge(d,c,1) as p:
            exercise(p,bool(recovery))
    supervised(images, live, session, os.getenv('R41_RECONNECT'))

def supervised(images,live,session,recovery=None,bridges=(1,)):
    live()
    with g.lock(g.PROBE) as fd:
        d=g.choose(g.link.discover(),g.PROBE)
        g.exclusive(d)
        print(g.utc(),d,'exclusive, operator absent')
        if recovery:
            backup=Path(recovery)
            check(sha(backup.read_bytes())==before,'snapshot')
            with g.Control(d,2) as c:
                for i in bridges:
                    check(g.fields(c.ask(f'DIAG {i}'))['enabled']=='1','previous bridge')
                for i in bridges:
                    c.ask(f'UART {i} OFF')
                g.idle(c)
            print(g.utc(),'RECONNECT after host termination, new time origin')
            touched=[3,2,1]
            started=True
        else:
            with g.Control(d,2) as c:
                g.idle(c)
            g.inspect(d,fd)
            with tempfile.TemporaryDirectory() as temp:
                buf=snapshot(d,fd,Path(temp))
            check(sha(buf)==before,'B staging area changed')
            backup=Path(tempfile.mkdtemp(prefix='r41-original-' if images[2].name=='B.bin' else 'r73-original-',dir='/dev/shm'))/'window'
            backup.write_bytes(buf)
            print('Private rollback window',backup)
            touched=[]
            started=False
        try:
            if not recovery:
                for i in (3,2,1):
                    live()
                    touched.append(i)
                    program(d,fd,i,images[i])
            with g.Control(d,2) as c:
                g.idle(c)
                started=True
                session(d,c,recovery)
            with tempfile.TemporaryDirectory() as temp:
                actual=snapshot(d,fd,Path(temp))
            check(actual==candidate,'full comparison failed')
            print(g.utc(),'matched',len(actual),'bytes')
            for i,f in images.items():
                with tempfile.TemporaryDirectory() as temp,target.Route(d,fd,15,i).owned() as r:
                    g.gate()
                    r.call(f'dump_image {temp}/base 0x10000000 49152')
                    base=Path(temp,'base').read_bytes()
                    wanted=bytearray(f.read_bytes())
                    if i==2:
                        wanted[40960:40960+1536]=b''.join(bytes([x])*256 for x in [0x41,0x51,0x73,0x42,0x52,0x64])
                    check(base==wanted,'base/journal changed')
                    print(g.utc(),'verified base and markers',i)
        finally:
            signal.signal(signal.SIGTERM,signal.SIG_IGN)
            signal.signal(signal.SIGINT,signal.SIG_IGN)
            g.cleaning=True
            failures=[]
            for i in reversed(touched):
                if i==2 and started:
                    try:
                        restore(d,fd,backup.read_bytes())
                    except Exception as exc:
                        print('restore failure',exc)
                        failures.append(str(exc))
                try:
                    program(d,fd,i,SILENT)
                except Exception as exc:
                    failures.append(str(exc))
            time.sleep(4)
            g.inspect(d,fd)
            with g.Control(d,2) as c:
                g.idle(c)
            check(not failures,str(failures))
            backup.unlink()
            backup.parent.rmdir()
            print(g.utc(),'handback verified, original staging bytes restored')
    print(g.utc(),'released silent')

if __name__=='__main__':
    signal.signal(signal.SIGTERM,interrupt)
    main()
