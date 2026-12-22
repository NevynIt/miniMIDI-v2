"""Finite RawMIDI proof with a sample-exact independent host reference."""
import hashlib
import struct
import time
from board import console, verify, cmd, require, device, gate


def reference(k,v):
    step = round(440*2**((k-69)/12)*2**32/48000)
    for i in range(12000):
        a = ((i*step)&0xffffffff)>>16
        tri = min(a,65535-a)-16384
        yield int(int(tri*v/256)*(i*48 if i<240 else 12000-i)/12000)


def capture(p):
    raw = ''.join(cmd(p,'pcm '+str(i)) for i in range(50))
    require(len(raw)==48000,'Incomplete render')
    return bytes.fromhex(raw)


def send(m,*b):
    gate()
    require(m.write(bytes(b))==3,'MIDI write failed')
    time.sleep(.03)


if __name__=='__main__':
    with console() as p:
        require('build=Reed137' in verify(p),'Expected Reed137')
        require(cmd(p,'status')=='SD active=0 ready=0 oe=0','Detach SD first')
        path = device('3-3:1.2/sound/card*/midiC*D0','/dev/snd')
        with open(path,'wb',buffering=0) as m:
            try:
                for k,v in [(62,72),(69,108),(62,72)]:
                    send(m,144,k,v)
                    print(cmd(p,'voice'))
                    a = capture(p)
                    require(a==struct.pack('>12000h',*reference(k,v)),'Sample mismatch')
                    print(k,v,hashlib.sha256(a).hexdigest())
                    send(m,128,k,0)
                    require(not any(capture(p)),'Note-off failed')
                send(m,144,65,112)
                require(any(capture(p)),'No attack')
                send(m,176,120,0)
                require(not any(capture(p)),'Panic failed')
                print('Note-offs and CC120 cleared every sample')
            finally:
                print(cmd(p,'clear'))
                print(cmd(p,'voice'))
