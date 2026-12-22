"""Private build. Two new FAT16 superfloppies. No block device arguments."""
import hashlib
from pathlib import Path
import struct
import sys
import zipfile

out = Path(sys.argv[1])
archive = Path(sys.argv[2])
sha = lambda b: hashlib.sha256(b).hexdigest()
assert sha(archive.read_bytes()) == 'eef46569aba3d2fb7eaefeca8a9380409195fb5623ba1ac6a9ff1f2e40f2baac'
root = 'miniMIDI/R115-01/'
with zipfile.ZipFile(archive) as z:
    payload = {n[len(root):]: z.read(n) for n in z.namelist() if n.startswith(root)}
assert len(payload) == 10 and sum(map(len, payload.values())) == 15194857
for row in payload['SHA256.TXT'].decode().splitlines():
    digest, name = row.split()
    assert sha(payload[name]) == digest
assert sha(payload['BANK.BIN']) == '405e5ba4482cea08e59bae2790c66fe1b57365cff58466c37e56f9b5c1c2c90d'

def entry(name, attr, first=0, size=0):
    return struct.pack('<11sB10xHHHI', name.encode().ljust(11), attr, 0,
                       (46<<9)+(12<<5)+22, first, size)

def long_name(text, alias):
    chk = 0
    for v in alias.encode().ljust(11):
        chk = (((chk >> 1) | (chk << 7)) + v) & 255
    s = (text+'\0').ljust(13, '\uffff').encode('utf-16le')
    return struct.pack('<B10sBBB12sH4s', 65, s[:10], 15, 0, chk, s[10:22], 0, s[22:])

def build(curated):
    label = 'NIGHTUSB' if curated else 'SIMSTUDIO'
    img = bytearray(32768*512)
    def place(lba, data):
        pos = lba*512
        img[pos:pos+len(data)] = data
    # Reserved 4 + two 32-sector FATs + 320 root entries. 4-sector clusters.
    place(0, struct.pack('<3s8sHBHBHHBHHHIIBBBI11s8s', b'\xeb\x3c\x90', b'miniMIDI',
                         512, 4, 4, 2, 320, 32768, 248, 32, 32, 64, 0, 0, 128, 0,
                         41, 0x12100000 + curated, label.encode().ljust(11), b'FAT16   '))
    img[510:512] = b'\x55\xaa'
    place(68, entry(label, 8)+long_name('miniMIDI','MINIMIDI')+entry('MINIMIDI',16,2))
    place(88, entry('.',16,2)+entry('..',16)+entry('R115-01',16,3))
    directory = entry('.',16,3)+entry('..',16,2)
    fat = [65528,65535,65535,65535]
    names = ['BANK.BIN','START.HTM','LICENSE.TXT','CREDITS.TXT']
    if not curated:
        names += sorted(payload.keys()-set(names))
    for name in names:
        data = payload[name]
        base, ext = name.split('.')
        alias = base.ljust(8)+ext[:3]
        if len(ext)>3:
            alias = 'PACK~1  JSO'
            directory += long_name(name, alias)
        first = len(fat)
        directory += entry(alias, 33, first, len(data))
        place(88+(first-2)*4, data)
        fat += list(range(first+1,first+(len(data)+2047)//2048))+[65535]
    place(92,directory)
    for lba in (4,36):
        place(lba, struct.pack('<%dH'%len(fat), *fat))
    assert len(img)==16777216 and len(fat)<=8172
    (out/(label+'.img')).write_bytes(img)
    print(label,sha(img))
    return img

sim = build(False)
demo = build(True)
def array(name, data):
    return 'static constexpr uint8_t '+name+'[] = {\n'+',\n'.join(
        ','.join(map(str,data[i:i+48])) for i in range(0,len(data),48))+'};\n'
def hashes(data, n):
    return b''.join(hashlib.sha256(data[i:i+n]).digest() for i in range(0,len(data),n))
# No backing data for the real bank. Require per-block SHA before each exposure.
meta = demo[:96*512]
bank = demo[96*512:224*512]
assert bank[:64648] == payload['BANK.BIN'] and not any(bank[64648:])
header = array('bankHashes',hashes(bank,2048))
header += '#ifdef CURATED\n'
# Store only nonzero metadata sectors and the public supporting documents.
slots = [i for i in range(96) if any(meta[i*512:(i+1)*512])]
header += array('lbas', slots)+array('metadata',b''.join(meta[i*512:(i+1)*512] for i in slots))
header += array('documents',demo[224*512:].rstrip(b'\0'))
header += '#else\n'+array('pageHashes',hashes(sim,16384))+'#endif\n'
(out/'public.h').write_text(header)
