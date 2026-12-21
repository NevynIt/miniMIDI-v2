"""R73, direct UART to B. Only post-launch sampler queries use I2C via A."""
from pathlib import Path
import binascii, signal, struct, subprocess, sys, time
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root.parent/'r41/full'))
from physical import supervised,g,check,sha,candidate,interrupt,peer,witness,IDS
from run import LEDGER
claim='79d3729b267d'
base=root/'build/base.bin'
offer=b'RP2040 B 50447350C057631C 684018 SAMPLER 1458176 '+sha(candidate).encode()

def live():
    g.gate()
    state=subprocess.check_output(['python3',LEDGER,'status'],text=True)
    check(f'Active R73 by 01a28ff3-27f0-73d3-bc86-1d20dd3f7307 ({claim})' in state.splitlines(),'claim')
    g.gate()

def frame(serial,cmd):
    body=struct.pack('>Hc',serial,cmd[0].encode())
    if cmd.startswith('D'):
        i=int(cmd[1:])
        assert 0<=i<356
        body+=struct.pack('>H',i)+candidate[i*4096:(i+1)*4096]
    elif cmd in 'BPHFG':
        body+=offer
    return b'Us'+struct.pack('>H',len(body)+2)+body+struct.pack('>H',binascii.crc_hqx(body,65535))

def receipt(buf,seq,reset_poll):
    # A reset can precede the reply with NUL bytes. Sequence high bytes
    # can also be zero. Never strip bytes from a valid reply.
    for offset in range(min(len(buf)-59,9 if reset_poll else 1)):
        if offset and buf[offset-1]:
            break
        msg=buf[offset:offset+60]
        if msg[:2]==seq.to_bytes(2,'big') and not binascii.crc_hqx(msg,65535):
            check(msg[-3]==0,'unterminated')
            return offset,msg[2:58].split(b'\0')[0].decode()
    return None

def session(d,c,recovery):
    print(g.utc(),'Starting at sector zero')
    with g.bridge(d,c,1) as a,g.bridge(d,c,2) as b:
        exercise(a,b)

def exercise(a,b):
    start=time.monotonic()
    def ms(t):
        return round((time.monotonic()-t)*1000,2)
    a.timeout=.25
    b.timeout=.1
    b.write_timeout=1.5
    seq=0
    def send(cmd,reset_poll=False):
        nonlocal seq
        g.gate()
        t=time.monotonic()
        seq+=1
        data=frame(seq,cmd)
        check(b.write(data)==len(data),'short write')
        if cmd in ('R','F','G'):
            val='SENT'
        else:
            buf=b''
            limit=3500 if cmd in ('P','H') else 1100 if cmd.startswith('D') else 100
            val='TIMEOUT'
            while len(buf)<68 and ms(t)<limit:
                g.gate()
                buf+=b.read(max(1,60-len(buf)))
                answer=receipt(buf,seq,reset_poll)
                if answer:
                    offset,val=answer
                    if offset:
                        print('RESET PREFIX',offset,'NUL')
                    break
                if len(buf)>=60 and (not reset_poll or buf[0]):
                    break
            if val=='TIMEOUT' and buf:
                print('Incomplete or invalid receipt',len(buf),buf[:6].hex())
        print(ms(start),'UART',cmd,ms(t),val)
        return val
    def ask(cmd,want):
        check(send(cmd)==want,'expected '+want)
    def side(cmd):
        g.gate()
        a.write((cmd+'\n').encode())
        val=a.read_until(size=100).decode().strip()
        print(ms(start),'A',cmd,val)
        return val
    def see():
        check(side('CS')==witness,'C identity')
    def transfer(first,end):
        t=time.monotonic()
        for i in range(first,end):
            if i%16==0:
                see()
            for attempt in range(3):
                val=send(f'D{i:03}')
                if val=='ACK' or (attempt and val=='DUP'):
                    break
                check(val=='TIMEOUT','data rejected')
                time.sleep(.15)
                b.reset_input_buffer()
            else:
                raise TimeoutError('data retry limit')
        print('TRANSFER',first,end,ms(t),'ms')
    def boot(cmd,want,sampler=False):
        t=time.monotonic()
        if cmd=='BR':
            check(side('BR')=='SENT','confirmed reset')
        else:
            ask(cmd,'SENT')
        time.sleep(.045)
        while ms(t)<8000:
            val=side('BS') if sampler else send('S',True)
            if val not in ('NO WRITE','NO REPLY','TIMEOUT'):
                check(val==peer+want,val)
                print('BOOT',cmd,want,ms(t),'ms')
                see()
                return
            time.sleep(.025)
        raise TimeoutError('boot')
    a.write(b'\n')
    check(side('ID')=='A '+IDS[0],'A')
    see()
    ask('S',peer+'ORIGINAL')
    ask('B','READY')
    transfer(0,352)
    boot('R','ORIGINAL')
    ask('D352','DENIED')
    ask('P','RESUMED 352')
    transfer(352,356)
    ask('H','VERIFIED')
    boot('F','ROLLBACK_WDT')
    ask('H','VERIFIED')
    boot('G','SAMPLER CONFIRMED',True)
    for i in range(2):
        check(side('BM')=='MIX 6b8e2237' and side('BN')=='MIX 604f4e8d','render')
        if not i:
            boot('BR','SAMPLER CONFIRMED',True)
    see()

if __name__=='__main__':
    check(sys.argv[1:]==['--assigned',claim],'assignment')
    check(sha(base.read_bytes())=='44cab2e30f88c9d2a87063d2dd54a047ba2f65c6c3301dec3487161faafce550','build')
    signal.signal(signal.SIGTERM,interrupt)
    previous=list(Path('/dev/shm').glob('r73-original-*/window'))
    check(not previous,'outstanding snapshot')
    supervised(dict.fromkeys((1,2,3),base),live,session)
