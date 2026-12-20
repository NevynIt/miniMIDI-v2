"""Small synthetic FAT16 volume plus an equivalent embedded bundle. No block device access."""
import struct
from pathlib import Path
import sys

names = ['MANIFEST.TXT','START.HTM','APC.HTM','AFTER.MMS','GLASS.TXT','QUIET.LUA']

def generate(root):
    # 16 MiB superfloppy, 2 KiB clusters. One FAT of 32 sectors.
    image = bytearray(16*1024*1024)
    image[:11] = b'\xeb\x3c\x90miniMIDI'
    struct.pack_into('<HBHBHHBHHHII', image,11,512,4,1,1,512,32768,248,32,63,255,0,0)
    image[54:62]=b'FAT16   '
    image[510:516]=b'\x55\xaa\xf8\xff\xff\xff'
    def entry(pos,name,cl,size,kind=32):
        struct.pack_into('<11sB14xHI',image,pos,name.encode(),kind,cl,size)
    entry(33*512,'MINIMIDI   ',2,0,16)
    data=65*512
    entry(data,'.          ',2,0,16)
    entry(data+32,'..         ',0,0,16)
    struct.pack_into('<H',image,516,65535)
    cluster=3
    bundle=bytearray()
    for i,name in enumerate(names):
        raw=(root/'miniMIDI'/name).read_bytes()
        bundle+=struct.pack('<I',len(raw))+raw
        base,ext=name.split('.')
        entry(data+64+i*32,base.ljust(8)+ext,cluster,len(raw))
        pos=data+(cluster-2)*2048
        image[pos:pos+len(raw)]=raw
        end=cluster+(len(raw)+2047)//2048
        assert end<8192
        while cluster<end:
            struct.pack_into('<H',image,512+2*cluster,cluster+1 if cluster+1<end else 65535)
            cluster+=1
    (root/'disk.img').write_bytes(image)
    (root/'kit.bin').write_bytes(bundle)
    (root/'bundle.S').write_text('.section .rodata\n.global bundle\nbundle:\n.incbin "'+str(root.resolve()/'kit.bin')+'"\n.section .note.GNU-stack,""\n')

if __name__=='__main__':
    for path in sys.argv[1:]: generate(Path(path))
