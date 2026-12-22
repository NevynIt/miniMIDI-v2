"""Pack only R98 and its Halo subset. All sectors below belong to a disposable FAT16 image."""
from pathlib import Path
import hashlib, re, struct, sys, zipfile, zlib

b = Path(sys.argv[1])
r = b/'source/labs/mmedia/r98/stage'
bank = (r/'BANK.BIN').read_bytes()
lic = (r/'LICENSE.TXT').read_bytes()
assert (len(bank), zlib.crc32(bank), len(lic), zlib.crc32(lic)) == (64648,0xbf5ab681,1064,0x1b3cf4be)
assert zlib.crc32(bank[16:]) == 0xafc94874
id_, root, reserved, start, frames = struct.unpack_from('<BBHII',bank,16+9*12)
pcm = bank[start:start+2*frames]
assert (id_,root,reserved,frames,zlib.crc32(pcm)) == (9,72,0,5568,0x02e54042)
entry = struct.pack('<BBHII',9,72,0,28,frames)
halo = struct.pack('<4sHHII',b'MMB1',1,1,len(pcm)+28,zlib.crc32(entry+pcm)) + entry + pcm
files = {'BANK.BIN':bank,'HALO.BIN':halo,'LICENSE.TXT':lic}
manifest = 'miniMIDI NIGHT8 USB 1\r\n' + ''.join(
    f'{name} {len(data)} {zlib.crc32(data):08x}\r\n' for name,data in files.items())
files['INDEX.TXT'] = manifest.encode('ascii')
with zipfile.ZipFile(b/'NIGHT8-USB.zip','w') as z:
    for name,data in files.items():
        z.writestr(zipfile.ZipInfo('miniMIDI/NIGHT8/'+name,(2026,12,21,0,0,0)),data,zipfile.ZIP_DEFLATED)
with zipfile.ZipFile(b/'NIGHT8-USB.zip') as z:
    assert z.testzip() is None
    assert {name:z.read('miniMIDI/NIGHT8/'+name) for name in files} == files
print(manifest.strip().replace('\r',''))
print('ZIP SHA256',hashlib.sha256((b/'NIGHT8-USB.zip').read_bytes()).hexdigest())

# R34 FAT16 geometry with a second mirrored FAT, two directories and
# deliberately non-contiguous chains. Empty bytes are never sent to real media.
disk = bytearray(16*1024*1024)
disk[:11] = b'\xeb\x3c\x90miniMIDI'
struct.pack_into('<HBHBHHBHHHII',disk,11,512,4,1,2,512,32768,248,32,63,255,0,0)
disk[54:62] = b'FAT16   '
disk[510:516] = b'\x55\xaa\xf8\xff\xff\xff'
def pos(c):
    return 97*512 + (c-2)*2048
def link(c,value=65535):
    struct.pack_into('<H',disk,512+c*2,value)
def entry(i,name,c,size=0):
    base,_,ext = name.partition('.') if name not in ('.','..') else (name,'','')
    struct.pack_into('<11sB14xHI',disk,i,(base.ljust(8)+ext.ljust(3)).encode(),32 if size else 16,c,size)
entry(65*512,'MINIMIDI',2)
for cluster in (2,3):
    link(cluster)
    entry(pos(cluster),'.',cluster)
    entry(pos(cluster)+32,'..',2 if cluster==3 else 0)
entry(pos(2)+64,'NIGHT8',3)
c=4
for i,(name,raw) in enumerate(files.items()):
    entry(pos(3)+64+i*32,name,c,len(raw))
    for k in range(0,len(raw),2048):
        chunk=raw[k:k+2048]
        disk[pos(c):pos(c)+len(chunk)] = chunk
        link(c,c+2 if k+2048<len(raw) else 65535)
        c+=2
disk[33*512:65*512] = disk[512:33*512]
(b/'fixture.img').write_bytes(disk)

# Keep the firmware free of any external sample bytes.
import json
(b/'expected.hpp').write_text('#pragma once\nnamespace usb_bank {\n'
    + f'constexpr char indexText[]={json.dumps(manifest)};\n'
    + f'constexpr unsigned haloCRC=0x{zlib.crc32(halo):08x}u;\n'
    + '}\n')
fat=Path(sys.argv[2])/'lib/tinyusb/lib/fatfs/source'
for name in ['ff.h','ff.c','diskio.h','ffunicode.c']:
    (b/name).write_bytes((fat/name).read_bytes())
cfg=(fat/'ffconf.h').read_text()
for flag,value in dict(FF_FS_READONLY=1,FF_USE_MKFS=0,FF_VOLUMES=1,FF_FS_MINIMIZE=3,
                       FF_USE_LFN=1,FF_MAX_LFN=64,FF_FS_RPATH=0,FF_FS_EXFAT=1,FF_LFN_UNICODE=2,
                       FF_FS_TINY=1).items():
    cfg,n=re.subn(r'#define '+flag+r'\s+\d+',f'#define {flag} {value}',cfg)
    assert n==1
(b/'ffconf.h').write_text(cfg)
