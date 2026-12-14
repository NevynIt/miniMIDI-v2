#!/usr/bin/env python3
"""Independent offline exact T057 UF2/descriptor/range check."""
import base64, hashlib, json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

UF2="5f37d94b0c33a058fa5bbfa8e1aa5d92a8ce8036f466785df9767a47af8dbebf"
MANIFEST="e2c0c342a00aa51c13644b55f1eaa7af6398b95abcf9c684ec0d0c87e64e2e72"
DESC="83a5b9990d28bdf526187de642b5b50591378deae03ebd9c2e96bc50ffb95dfb"
ELF="56de8bc0d96f394d3e108040e8fa1684153e2c5c7d8d4ef41899ea377108fb98"
BIN="e444e7514a11b16ac50caa2d7563fc665f421a7568c850c1e3832987f7becbe8"
RAM="f8493dc5f9396496306347230fcdc21fe330dc2d04cd99e12b82125337ce1fd8"
START,N,L,B=0x10000000,154,39424,39324
sha=lambda b:hashlib.sha256(b).hexdigest()


def read(path,digest):
    x=Path(path).read_bytes()
    if sha(x)!=digest: raise ValueError(f"wrong SHA-256: {path}")
    return x


def audit(uf2,m,desc,ram):
    a=read(uf2,UF2)
    assert len(a)==N*512
    raw=b""
    for i in range(N):
        b=a[i*512:(i+1)*512]
        assert struct.unpack_from("<8I",b)==(0x0a324655,0x9e5d5157,0x2000,START+i*256,256,i,N,0xe48bff56)
        assert struct.unpack_from("<I",b,508)==(0x0ab16f30,)
        raw+=b[32:288]
    assert len(raw)==L and sha(raw[:B])==BIN and raw[B:]==bytes(100)
    hand=json.loads(read(m,MANIFEST))
    assert hand["build"]=="T057-907b644dc8dd" and hand["candidate"]=="T054-907b644dc8dd"
    assert (hand["uf2SHA256"],hand["elfSHA256"],hand["binSHA256"])==(UF2,ELF,BIN)
    assert hand["usbDescriptors"]["sha256"]==DESC and hand["restoreRAMLayout"]["sha256"]==RAM
    d=read(desc,DESC); r=json.loads(read(ram,RAM))
    assert len(d)==185 and d[:2]==b"\x12\x01" and d[8:14]==bytes.fromhex("feca09400202")
    assert r["device"]["address"]=="0x20001110"
    assert r["restore"]["address"]=="0x200018a8" and r["restore"]["bytes"]==232
    assert r["controller"]["address"]=="0x20001990"
    sector=(L+4095)&~4095
    assert sector==40960 and sector-L==1536
    print(f"UF2 {UF2}: {N} family-ID blocks, 78,848-byte file; contiguous [0x10000000,0x10009a00) {L} B, SHA256 {sha(raw)}")
    print(f"BIN {B} B + 100 UF2 zeros; stock -v compares all {L} UF2 bytes")
    print(f"Stock mutation sectors 0..9 [0x10000000,0x1000a000); {sector-L} additional zero program bytes [0x10009a00,0x1000a000), not verified; full predicted vector SHA256 {sha(raw+bytes(sector-L))}")
    print(f"Linked descriptor SHA256 {DESC}, manifest {MANIFEST}, layout {RAM}")
    return a,raw,d


def main():
    if len(sys.argv)==5:
        audit(*sys.argv[1:])
        return
    root,shared=map(Path,sys.argv[1:])
    a,raw,d=audit(root/"mm2_reentry_restore.uf2",root/"build-manifest.json",root/"linked-usb-descriptors.bin",root/"restore-ram-layout.json")
    prefix="T057-907b644dc8dd"
    assert base64.b64decode((shared/(prefix+".uf2.b64")).read_bytes())==a
    assert base64.b64decode((shared/(prefix+"-usb-descriptors.b64")).read_bytes())==d
    assert read(shared/(prefix+"-build-manifest.json"),MANIFEST)==(root/"build-manifest.json").read_bytes()
    assert read(shared/(prefix+"-restore-ram-layout.json"),RAM)==(root/"restore-ram-layout.json").read_bytes()
    e=root/"mm2_reentry_restore.elf"
    read(e,ELF)
    assert read(root/"mm2_reentry_restore.bin",BIN)==raw[:B]
    with tempfile.TemporaryDirectory(dir=Path.cwd()) as p:
        q=Path(p)/"image.bin"
        subprocess.run(["arm-none-eabi-objcopy","-O","binary",str(e),str(q)],check=True)
        assert q.read_bytes()==raw[:B]
    syms={}
    for line in subprocess.check_output(["arm-none-eabi-nm","-S",str(e)],text=True).splitlines():
        p=line.split()
        if len(p)==4: syms[p[3]]=(int(p[0],16),int(p[1],16))
    got=b""
    for name,n in (("device_descriptor",18),("configuration",167)):
        a,b=syms[name]; assert b==n and START<=a<=START+B-n
        got+=raw[a-START:a-START+n]
    assert got==d
    print("Both public fallbacks match exact loaded file pins; ARM ELF objcopy and linked descriptor symbols agree. Offline only.")


if __name__=="__main__":
    main()
