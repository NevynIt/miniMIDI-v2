"""Compare every replay sample and independently open the portable assets."""
import csv
import hashlib
from pathlib import Path
import struct
import sys
import zlib
import wave

b=Path(sys.argv[1])
sections=b/'sections'
sections.mkdir(exist_ok=True)
image=(b/'ref.bin').read_bytes()
assert hashlib.sha256(image).hexdigest()=='e006a33aa5899f0c7c92c4f62c10661d5bedb0a98dd8a4d29a0091b880cf7abb'
live=(b/'full.pcm').read_bytes()
restart=(b/'reload.pcm').read_bytes()
assert len(live)==len(restart)==4*384000
assert hashlib.sha256(live).hexdigest()=='84caee3aaaa6254034a3d5b70518ea0823003b549b61d16be07c0bbcb5270bea'
assert struct.unpack_from('<4s5I',image)==(b'T160',48000,96000,2,1,zlib.crc32(image[:20]))
(sections/'tape.bin').write_bytes(image[:24])
song=image[24:-819200]
assert song[:4]==b'SQP1'
n=1997+song[8]*10+int.from_bytes(song[6:8],'little')*21
assert n==2427 and not any(song[n:])
(sections/'song.bin').write_bytes(song[:n])
for i in [1,2]:
    file=image[len(image)-409600*(3-i):][:409600]
    (sections/f'take{i}.r15').write_bytes(file)
    audio=bytearray()
    for j in range(200):
        page=file[j*2048:(j+1)*2048]
        assert struct.unpack_from('<III',page)==(0x3531544d,j,i)
        assert int.from_bytes(page[1932:1936],'little')==96000
        assert zlib.crc32(page[:2044])==int.from_bytes(page[2044:],'little')
        audio+=page[12:1932]
    off=(i-1)*768000
    assert live[off:off+768000]==audio*2
    assert restart[off+384000:off+768000]==audio
    if i==1:
        assert restart[:384000]==audio
    assert audio[:4]==audio[-4:]==bytes(4)
    peak=max(abs(x) for x, in struct.iter_unpack('<h',audio))
    assert 1000<peak<32767
    print(f'take {i} CRC {zlib.crc32(audio):08x} peak {peak} seam 0, bit-exact replay')
def events(name):
    with (b/name).open() as f:
        return [list(map(int,r)) for r in csv.reader(f)]
first=events('trace.csv')
again=events('restart.csv')
assert len(first)==42 and len(again)==28
assert [[r[0]-192000,*r[1:]] for r in again]==first[:28]
print('42 ordered MIDI events, 28 identical after restart with clock offset 192000')

# Listenable digital reference. No device or playback required.
with wave.open(str(b/'relay.wav'),'wb') as f:
    f.setparams((2,2,48000,0,'NONE','not compressed'))
    f.writeframes(live+restart[384000:768000])
