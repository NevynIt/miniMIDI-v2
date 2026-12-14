#!/usr/bin/env python3
"""Offline exact T029 artifact, source metadata, overlay and packet checks; no device access."""
import base64
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

BASE, N, LEN = 0x10000000, 135, 34540
UF2_SHA = "15cb236fba9a251d4cfaa5c149e25263f67c83f9ea33bff928eddf7429c47b6c"
PIN = {"mm2_reentry.elf":"c179c70dc0117e0e1a9dc7013e245ef3b2e03823277c1ed00a12555254eedfe4",
       "mm2_reentry.bin":"9114ad9255cf46030b0ff77cd471b0cafb11c8d8780622b0576faec868bc86e6",
       "mm2_reentry.uf2":UF2_SHA,
       "filemap.json":"3c158817e9eda07edb4f815ae75b19b001381c78440ed387928a4c62b7bf7e48",
       "source.sha256":"5349e8089ef9e1e3d1cfe124e1734bffee5d979a8d772a58264aaa04e938e4ed",
       "overlay-provenance/T023-release.json":"297487434b3a7eb04b846f478d45cd0a6c3ec17939ae490d5eb1053af37e36a8",
       "overlay-provenance/T023-reset.patch":"775bd985023c6b66fe39e1715f964b8aa71da60e1bf46f44e3a75fb67d8b453f",
       "overlay-provenance/base-usbd.c":"f15a6da11eca127b792bd04d3270e6ea3901b0a29c24f462d5687d63da1df6cb",
       "overlay-provenance/derived-usbd.c":"830410d8efc4194b677b7da5dc800846f34614690df2a6a59bf19e8481c45917",
       "overlay-provenance/usbd.c.o":"c9b4306290b3aa04793c566a5c85dbdf15b464ff33e63f1c77620083d137e7ce"}


def sha(b): return hashlib.sha256(b).hexdigest()


def payload(uf2):
    if len(uf2) != N*512 or sha(uf2) != UF2_SHA:
        raise ValueError("wrong UF2 length or digest")
    out = bytearray()
    for i in range(N):
        b = uf2[i*512:(i+1)*512]
        if (struct.unpack_from("<8I",b) !=
                (0x0a324655,0x9e5d5157,0x2000,BASE+i*256,256,i,N,0xe48bff56)
                or struct.unpack_from("<I",b,508)!=(0x0ab16f30,)):
            raise ValueError(f"wrong UF2 block {i}")
        out.extend(b[32:288])
    if len(out)!=34560 or any(out[LEN:]) or sha(out[:LEN])!=PIN["mm2_reentry.bin"]:
        raise ValueError("unexpected qualified BIN or UF2 pad content")
    return bytes(out)


def range_report(raw):
    sectored = (len(raw)+4095)&~4095
    stock = raw+bytes(sectored-len(raw))
    print(f"UF2 verify payload: [0x{BASE:x},0x{BASE+len(raw):x}) {len(raw)} bytes SHA-256 {sha(raw)}")
    print(f"Stock anticipated erase/program: [0x{BASE:x},0x{BASE+sectored:x}) {sectored} bytes SHA-256 {sha(stock)} (source-derived vector only)")
    print(f"Stock zero-fill tail: [0x{BASE+len(raw):x},0x{BASE+sectored:x}) {sectored-len(raw)} bytes, not verified by -v")


def exact_audit(root):
    root=root.resolve(strict=True)
    for name,h in PIN.items():
        assert sha((root/name).read_bytes())==h, name
        print(h,name)
    assert len((root/"source.sha256").read_text().splitlines())==32
    print("Builder source digest list: exactly 32 rows; full build qualification remains T029")
    shared = Path(os.environ["TINYRIG_SHARED"])/"builder/T029-5349e8089ef9.uf2.b64"
    buf = base64.b64decode(shared.read_bytes())
    assert buf==(root/"mm2_reentry.uf2").read_bytes()
    p=payload(buf)
    with tempfile.TemporaryDirectory(prefix="t031-audit.",dir=Path.cwd()) as temp:
        w=Path(temp)
        staged=w/"src/device/usbd.c"
        staged.parent.mkdir(parents=True)
        staged.write_bytes((root/"overlay-provenance/base-usbd.c").read_bytes())
        patch=root/"overlay-provenance/T023-reset.patch"
        subprocess.run(["git","apply","--check",str(patch)],cwd=w,check=True)
        subprocess.run(["git","apply",str(patch)],cwd=w,check=True)
        assert staged.read_bytes()==(root/"overlay-provenance/derived-usbd.c").read_bytes()
        elf=root/"mm2_reentry.elf"
        out=w/"from-elf.bin"
        subprocess.run(["arm-none-eabi-objcopy","-O","binary",str(elf),str(out)],check=True)
        raw=out.read_bytes()
        assert raw==(root/"mm2_reentry.bin").read_bytes() and p==raw+bytes(20)
    print("Exact offline overlay scratch apply reproduced derived hash; fallback == UF2; ELF objcopy == SDK BIN == UF2 minus 20 zero pad bytes")
    range_report(p)
    symbols={}
    for l in subprocess.check_output(["arm-none-eabi-nm","-S",str(elf)],text=True).splitlines():
        t=l.split()
        if len(t)==4:
            start,size,kind,name=t
            symbols[name]=int(start,16),int(size,16),kind
    def linked(name,n):
        addr,size,kind=symbols[name]
        assert size==n and 0<=addr-BASE and addr-BASE+n<=len(raw)
        print(f"{name} ELF addr 0x{addr:x}, size {size}, symbol {kind}")
        return raw[addr-BASE:addr-BASE+n]
    dev,cfg=linked("device_descriptor",18),linked("configuration",167)
    assert dev==bytes.fromhex("12 01 00 02 EF 02 01 40 FE CA 09 40 01 02 01 02 03 01")
    assert cfg[:9]==bytes.fromhex("09 02 A7 00 04 01 00 80 32")
    file=Path("t031-linked-descriptors.hex")
    file.write_text((dev+cfg).hex()+"\n")
    print(f"185 linked descriptor byte SHA-256 {sha(dev+cfg)}")
    print(f"Archived exact hex file SHA-256 {sha(file.read_bytes())}")
    obj=subprocess.check_output(["arm-none-eabi-objdump","-dr",str(root/"overlay-provenance/usbd.c.o")],text=True)
    linkedDis=subprocess.check_output(["arm-none-eabi-objdump","-d",str(elf)],text=True)
    for x,pat in ((obj,r"R_ARM_THM_CALL.*mm2_native_bus_reset_applied"),(linkedDis,r"\bbl\b.*<mm2_native_bus_reset_applied>")):
        lines=x.splitlines()
        hits=[i for i,l in enumerate(lines) if re.search(pat,l)]
        assert len(hits)==1
        ctx="\n".join(lines[hits[0]-7:hits[0]+2])
        assert "usbd_control_reset" in ctx
        print(ctx)
    assert symbols["mm2_native_bus_reset_applied"][2]=="T"
    print("One object relocation and one linked strong call after control reset and speed store consistent with frozen overlay.")


if __name__=="__main__":
    if len(sys.argv)==3 and sys.argv[1]=="--uf2-only":
        range_report(payload(Path(sys.argv[2]).read_bytes()))
    elif len(sys.argv)==3 and sys.argv[1]=="--offline-audit":
        exact_audit(Path(sys.argv[2]))
    else:
        sys.exit("usage: t031-audit.py --offline-audit <T029 artifact directory> | --uf2-only <exact UF2>")
