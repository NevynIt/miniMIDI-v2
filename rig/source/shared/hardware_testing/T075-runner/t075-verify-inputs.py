#!/usr/bin/env python3
"""Read only exact PCM1G1 T075 artifact bytes and calculate stock writer extent."""
import hashlib
import json
from pathlib import Path
import struct
import sys

BUILD="T075-022524f2ba6c"
SRC="T074-022524f2ba6c"
U="85d1f2a994702d7236d372734176017aec6e10e3f0c3e5b84b9e90452ab73a63"
M="d55af386e2a8b6a734535b573ca44fa60320c10d154f9988ea6abbbc4e11df91"
E="f35035d50e591808d13e7e2094991e982b2ae64bfe822b5ab8ac54674da0f4f4"
B="e28ab1cfa207f3c1748a764a999eacd4515030e1e4ce11763f65e4618630b1bc"
D="a703d5f8114e1409ce6e74e5fcf0f1ab8087942402bdc19f8bbc6b477f74019c"
R="345a3e48387c8918b0e913e00290c7017045e0e380901280428368913ceca245"
O="1f8489161ad0ed8d1fafff4e262de538a8ab05008c4b1278f04d5c1aee8be39b"
S="25f305b6276d1143bb1b29ec406ec7c7d82d2745244faff53d1cd9ce7a868c10"
ZERO="f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a"

def sha(b): return hashlib.sha256(b).hexdigest()
def need(x,e):
    if not x: raise ValueError(e)
def pin(p,s):
    b=Path(p).read_bytes()
    need(sha(b)==s,f"wrong SHA-256: {p}")
    return b

def audit(root,arch):
    root,arch=Path(root),Path(arch)
    m=json.loads(pin(root/"build-manifest.json",M))
    o=json.loads(pin(arch/"T069-p1g1.json",O))
    pin(arch/"T069-release.json",R)
    need(m["build"]==BUILD and m["candidate"]==SRC and m["T069_release_sha256"]==R
         and m["filemap_sha256"]==S,"exact candidate/release/source-map mismatch")
    pin(root/"filemap.json",S)
    need(m["artifacts"]["elf"]==dict(path="mm_pcm1g_capture.elf",sha256=E) and
         m["artifacts"]["bin"]==dict(path="mm_pcm1g_capture.bin",sha256=B) and
         m["artifacts"]["uf2"]==dict(path="mm_pcm1g_capture.uf2",sha256=U) and
         m["descriptors"]==dict(path="linked-device-config.bin",sha256=D),"artifact manifest mismatch")
    pin(root/"mm_pcm1g_capture.elf",E)
    u=pin(root/"mm_pcm1g_capture.uf2",U)
    bin_=pin(root/"mm_pcm1g_capture.bin",B)
    d=pin(root/"linked-device-config.bin",D)
    need(len(u)==73216 and len(bin_)==36520 and len(d)==145,"file length mismatch")
    want=bytes.fromhex(o["deviceHex"])+b"".join(bytes.fromhex(r[1]) for r in o["configBlocks"])
    need(d==want and d[:18].hex()=="12010002ef020140feca0940020301020301","descriptor/oracle mismatch")
    blocks=[]
    for i in range(len(u)//512):
        b=u[i*512:(i+1)*512]
        need(struct.unpack_from("<8I",b)==(0x0a324655,0x9e5d5157,0x2000,0x10000000+256*i,256,i,143,0xe48bff56)
             and struct.unpack_from("<I",b,508)==(0x0ab16f30,),f"bad UF2 block {i}")
        blocks.append(b[32:288])
    body=b"".join(blocks)
    need(body==bin_+bytes(88) and body[0x78a4:0x78a4+18]+body[0x7824:0x7824+127]==d,
         "ADDR payload vs BIN or linked descriptor mismatch")
    end=0x10000000+len(body); sector_end=(end+4095)&~4095
    footprint=dict(start=0x10000000,verifyEnd=end,verifyBytes=len(body),writeEnd=sector_end,
                   sectors=(sector_end-0x10000000)//4096,unverifiedZeroTailBytes=sector_end-end)
    need((end,len(body),sector_end,len(blocks),sector_end-end)==(0x10008f00,36608,0x10009000,143,256),
         "unexpected exact sector bounds")
    return dict(candidate=dict(build=BUILD,source=SRC,manifestSHA256=M,uf2SHA256=U,elfSHA256=E,
                               descriptorSHA256=D,sourceMapSHA256=S,releaseSHA256=R),
                footprint=footprint,profile=dict(port="3-1",vid="cafe",pid="4009",bcdDevice="0302",config=1,
                           product=o["strings"]["2"],serial=o["strings"]["3"]),
                payloadSHA256=sha(body),predictedStockProgramSHA256=sha(body+bytes(sector_end-end)),
                descriptorHex=d.hex())

if __name__=="__main__":
    if len(sys.argv)!=3: sys.exit("usage: t075-verify-inputs.py <exact T075 files> <architect>")
    try: print(json.dumps(audit(sys.argv[1],sys.argv[2]),indent=2))
    except (OSError,ValueError,TypeError,KeyError) as e:
        sys.exit(f"STOP: {e}")
