from pathlib import Path
import struct
import hashlib
import json
b=Path('build')
app=(b/'sampler.bin').read_bytes()
sp,pc=struct.unpack_from('<II',app,256)
assert sp==0x20042000 and 0x10010100<pc<0x10014000 and pc%2
assert len(app)<=16384
blob=app.ljust(16384,b'\xff')+(b/'bank.bin').read_bytes()
assert len(blob)==356*4096
def digest(buf):
    return hashlib.sha256(buf).hexdigest()
idx=dict(uid="50447350C057631C",role="B",family="RP2040",jedec="684018",
         offset=65536,bytes=len(blob),vector_offset=256,sp=hex(sp),entry=hex(pc),
         code_bytes=len(app),pcm_offset=16384,hash=digest(blob),stride=4096,
         sectors=[digest(blob[i:i+4096]) for i in range(0,len(blob),4096)])
(b/'index.json').write_text(json.dumps(idx,indent=2)+'\n')
(b/'candidate.bin').write_bytes(blob)
(b/'digest.h').write_text('#define HASH "'+idx['hash']+'"\n#define PREFIX "'+digest(blob[:352*4096])+'"\n')
print(len(blob),hex(pc),idx['hash'])
