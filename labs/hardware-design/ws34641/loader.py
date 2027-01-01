"""Append one invalid boot header to a stock RP2040 runtime on first install."""
import struct
import sys
from pathlib import Path
src, dest = map(Path, sys.argv[1:])
buf=bytearray(src.read_bytes())
assert buf and len(buf)%512==0
count=len(buf)//512
assert count*256<=0x20000
for i in range(count):
    off=i*512
    assert struct.unpack_from('<8I',buf,off)==(0x0a324655,0x9e5d5157,0x2000,0x10000000+i*256,256,i,count,0xe48bff56)
    struct.pack_into('<I',buf,off+24,count+1)
blank=buf[:512]
struct.pack_into('<III',blank,12,0x10020000,256,count)
blank[32:508]=bytes(476)
dest.write_bytes(buf+blank)
