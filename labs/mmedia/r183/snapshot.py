"""A read-only FAT12 volume. Its second file is also the XIP factory project."""
from pathlib import Path
import sys

project = Path(sys.argv[1]).read_bytes()
guide = (b"Crossing 1.5 / standalone RP\r\n"
         b"J1 CDC: id, on, pc, play, panic, bootsel. Select 48k stereo first.\r\n"
         b"Factory copy only. No SD passthrough. Never seat the LCD HAT directly.\r\n")
image = bytearray(256 * 512)
def write(pos, data):
    image[pos:pos+len(data)] = data

write(0, b'\xeb\x3c\x90MINIMIDI')
write(11, bytes([0,2,1,1,0,2,16,0,0,1,248,1,0,1,0,1,0]))
write(36, b'\x80\x00\x29\x65\x01\x00\x00MINIMIDI   FAT12   ')
write(510, b'\x55\xaa')
write(1536,b'MINIMIDI   \x08')
alloc = [0xff8, 0xfff]
for i,(name, content) in enumerate([(b'README  TXT',guide),(b'CROSSINGMMP',project)]):
    first = len(alloc)
    last = first + (len(content)+511)//512-1
    assert last < 254
    pos = 1568+i*32
    write(pos, name+b'\x21')
    write(pos+26, first.to_bytes(2,'little')+len(content).to_bytes(4,'little'))
    write(512*(first+2),content)
    alloc.extend(range(first+1,last+1))
    alloc.append(0xfff)
fat = sum(v << (12*i) for i,v in enumerate(alloc)).to_bytes(512,'little')
write(512, fat*2)
assert image[2560:2560+len(project)] == project
Path(sys.argv[2]).write_bytes(image)
