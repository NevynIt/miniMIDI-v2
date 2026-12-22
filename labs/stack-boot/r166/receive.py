"""Decode a captured R166 USB serial 'save' stream. No device I/O."""
import struct,sys,zlib
from pathlib import Path
def decode(blob):
    mark=b'MM166\n'
    offset=blob.index(mark)+len(mark)
    out=bytearray(1024)
    header=False
    while True:
        pos,n=struct.unpack_from('<II',blob,offset)
        offset+=8
        if not n:
            if not header or not pos or len(out)!=pos:raise ValueError("unfinished export")
            break
        if header or pos+n>600000 or offset+n>len(blob):raise ValueError("truncated or invalid block")
        if pos==0 and n==1024:header=True
        elif pos!=len(out) or n>512:raise ValueError("unexpected offset")
        out[pos:pos+n]=blob[offset:offset+n]
        offset+=n
    magic,size,generation,count=struct.unpack_from('<4sIII',out)
    if magic!=b'MMP1' or size!=len(out) or not generation or not 1<=count<=20:raise ValueError("invalid project")
    if zlib.crc32(out[:1020])!=struct.unpack_from('<I',out,1020)[0]:raise ValueError("directory CRC")
    end=1024
    for i in range(count):
        pos,n,crc=struct.unpack_from('<III',out,52+i*48)
        if pos!=end or pos+n>size or zlib.crc32(out[pos:pos+n])!=crc:raise ValueError("section CRC or range")
        end+=n
    if end!=size:raise ValueError("trailing bytes")
    return bytes(out)
if __name__=="__main__":
    data=decode(Path(sys.argv[1]).read_bytes())
    with Path(sys.argv[2]).open('xb') as f:f.write(data)
    print("MMP1 checked",len(data),"bytes")
