"""Independently verify sections changed in the native / WASM / native transfer."""
from pathlib import Path
import struct,hashlib,zlib,wave

def load(name,gen):
    b=Path(name).read_bytes()
    assert struct.unpack_from('<4sII',b)==(b'MMP1',len(b),gen)
    assert zlib.crc32(b[:1020])==int.from_bytes(b[1020:1024],'little')
    table={}
    for i in range(b[12]):
        key,start,n,crc=struct.unpack_from('<36sIII',b,16+i*48)
        key=key.rstrip(b'\0').decode()
        assert key not in table
        table[key]=b[start:start+n]
        assert len(table[key])==n and zlib.crc32(table[key])==crc
    return table

s=load('reference/Crossing.mmp',2)
a=load('build/After.mmp',3)
b=load('build/Return.mmp',4)
for key in ['Wood.wav','Dusk.wav','keys.p85','LICENSE.txt','liner.txt']:
    assert s[key]==a[key]==b[key]
assert set(a)==set(b)
assert {k for k in a if a[k]!=b[k]}=={'panel.apc','player.bin'}
assert a['player.bin'][8+350:]==b['player.bin'][8+350:]
print('MMP1 native 3 to WASM 4,',len(a)-2,'sections byte-identical including PB01, SQP1, T160 and both takes')
pcm=Path('build/take.pcm').read_bytes()
assert len(pcm)==400000*4
for start in [96000,144000,192000,240000,304000,352000]:
    data=pcm[start*4:(start+48000)*4]
    print('lap',start,'CRC32',format(zlib.crc32(data),'08x'),'last / first LR',struct.unpack('<4h',data[-4:]+data[:4]))
with wave.open('build/Crossing.wav','wb') as f:
    f.setparams((2,2,48000,0,'NONE',''))
    f.writeframes(pcm)
events=Path('build/events.bin').read_bytes()
with open('build/events.csv','w') as f:
    print('frame,cable,status,a,b',file=f)
    for row in struct.iter_unpack('<QBBBB',events):
        print(*row,file=f,sep=',')
