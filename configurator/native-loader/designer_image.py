"""Validate a trusted test build before switching an assigned A or C into BOOTSEL."""
import json
import struct
import zlib

def validated(folder, board, name):
    if board not in ('pico','r9_weact') or name not in ('Tracks','Rhythm','Patch','Compact','rack','APC'):
        raise ValueError('Choose a local test fixture for this board')
    path = folder / f'{board}-{name}.uf2'
    buf = path.read_bytes()
    core = (folder/'fw'/board/'receiver.uf2').read_bytes()
    ref = json.loads((folder / f'{name}-ref.json').read_text())[board]
    def ensure(ok):
        if not ok:
            raise ValueError('Unexpected receiver or invalid firmware image')
    first = int(board=='r9_weact')
    ensure(len(buf)==ref['uf2'] and len(buf)%512==0 and len(core)<len(buf))
    ensure(buf[:512*first]==core[:512*first])
    extra=bytearray()
    for i,at in enumerate(range(512*first,len(buf),512)):
        address=0x10000000+(256*i if at<len(core) else 65536+len(extra))
        ensure(address+256<=0x10200000)
        family=0xe48bff59 if first else 0xe48bff56
        ensure(struct.unpack_from('<8I',buf,at)==(0xa324655,0x9e5d5157,0x2000,address,256,i,len(buf)//512-first,family))
        ensure(struct.unpack_from('<I',buf,at+508)[0]==0xab16f30)
        if at<len(core):
            ensure(buf[at+28:at+512]==core[at+28:at+512])
        else:
            extra.extend(buf[at+32:at+288])
    magic,abi,n,f,g,k,base,crc=struct.unpack_from('<8I',extra)
    ensure(abi==0x4d4d0201 and n==ref['group'] and extra[32+n-16]==first+1)
    ensure(0x20010000<=base<base+n<=0x20020000 and base%2048==0)
    size=32+n+f+g+8*k+128
    if magic==0x3242464d:
        m,length=struct.unpack_from('<2I',extra,size)
        ensure(m==0x3153434d)
        size+=length
    else:
        ensure(magic==0x3142464d)
    ensure(size<=len(extra)<size+256 and zlib.crc32(extra[:28]+extra[32:size])==crc)
    return path
