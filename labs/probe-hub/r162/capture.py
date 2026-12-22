"""Decode the simulated ST7789's actual RAMWR bytes, no external dependencies."""
import pathlib, struct, zlib
def chunk(name, data):
    return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data))
for name in ['start','play','refusal','follow','pattern','panic']:
    pix=pathlib.Path(name+'.rgb').read_bytes()
    assert len(pix)==115200
    buf=bytearray()
    for i,(v,) in enumerate(struct.iter_unpack('>H',pix)):
        if not i%240: buf.append(0)
        buf.extend(((v>>11)*255//31, ((v>>5)&63)*255//63, (v&31)*255//31))
    pathlib.Path(name+'.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',240,240,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(buf,9))+chunk(b'IEND',b''))
