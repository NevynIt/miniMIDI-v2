#!/usr/bin/env python3
"""Offline T041 PCM UF2/descriptor/range check; no device access."""
import argparse
import base64
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile

UF2 = "4e2a2f42ca1c4edb333a4686b658b759293c3c6d431e936365f6b8dd541002bd"
MANIFEST = "eea95a042dc98ec1320ca0083e4f5b1f46dfd949c82c3fc6b110b71854b61473"
ELF = "82e47499ce14e26fed1b1e03a5a2f67eb44fe41ea4f81cae5bd1ef430b91d86b"
BIN = "8d866e81e4607c12d190ca9cd13c1346955691c57a7086125cc6555dd241e23d"
DESC = "3d190429ba80140113571705cbefa84691877225e678bf4fe0b6aad877975189"
T034 = "e908a0de85089ecb7feee028d49c72f205284f59568f5c9b5aecc8b9d65714b3"
ORACLE = "75910e4d4e3feb6c3a4b025b331f8309f3883800f9cc8da69c2969fd1cea6f95"
BASE, C, PAGE, SECTOR, BIN_LEN = 0x10000000, 96, 256, 4096, 24444


def sha(b):
    return hashlib.sha256(b).hexdigest()


def need(cond, message):
    if not cond:
        raise ValueError(message)


def pinned(path, digest):
    b = path.read_bytes()
    need(sha(b) == digest, f"wrong SHA-256: {path}")
    return b


def payload(uf2):
    need(len(uf2) == C * 512 and sha(uf2) == UF2, "wrong PCM UF2 container length/hash")
    parts = []
    for i in range(C):
        b = uf2[i*512:(i+1)*512]
        head = (0x0a324655, 0x9e5d5157, 0x2000, BASE+i*PAGE, PAGE, i, C, 0xe48bff56)
        need(struct.unpack_from("<8I", b) == head and
             struct.unpack_from("<I", b, 508) == (0x0ab16f30,), f"bad RP2040 UF2 block {i}")
        parts.append(b[32:32+PAGE])
    addressed = b"".join(parts)
    need(sha(addressed[:BIN_LEN]) == BIN and addressed[BIN_LEN:] == bytes(132), "wrong BIN or UF2 pad")
    need(len(addressed) == C * PAGE == 6 * SECTOR, "payload isn't aligned to six full sectors")
    return addressed


def main():
    arg = argparse.ArgumentParser(description=__doc__)
    arg.add_argument("uf2", type=Path)
    arg.add_argument("manifest", type=Path)
    arg.add_argument("descriptors", type=Path)
    arg.add_argument("release", type=Path)
    arg.add_argument("oracle", type=Path)
    arg.add_argument("--fallback-uf2", type=Path)
    arg.add_argument("--fallback-desc", type=Path)
    arg.add_argument("--elf", type=Path)
    arg.add_argument("--bin", type=Path)
    a = arg.parse_args()
    file = pinned(a.uf2, UF2)
    raw = payload(file)
    m = json.loads(pinned(a.manifest, MANIFEST))
    need(m["build"] == "T041-2f07b0374fce" and m["candidate"] == "T036-2f07b0374fce" and
         m["uf2SHA256"] == UF2 and m["binSHA256"] == BIN and m["elfSHA256"] == ELF and
         m["usbDescriptors"]["sha256"] == DESC and m["usbDescriptors"]["bytes"] == 145,
         "Builder manifest links mismatch")
    d = pinned(a.descriptors, DESC)
    r = json.loads(pinned(a.release, T034))
    o = json.loads(pinned(a.oracle, ORACLE))
    dev = bytes.fromhex(o["deviceHex"])
    cfg = b"".join(bytes.fromhex(x) for _,x in o["configBlocks"])
    need((len(dev),len(cfg)) == (18,127) and d == dev+cfg and
         (sha(dev),sha(cfg)) == (r["deviceDescriptorSHA256"],r["configDescriptorSHA256"]),
         "Builder descriptor bytes differ from frozen contract")
    for fallback, expected in ((a.fallback_uf2,file),(a.fallback_desc,d)):
        if fallback:
            need(base64.b64decode(b"".join(fallback.read_bytes().split()),validate=True) == expected,
                 f"staged fallback does not match: {fallback}")
    if a.elf:
        pinned(a.elf, ELF)
        with tempfile.TemporaryDirectory(prefix="t046-audit.",dir=Path.cwd()) as temp:
            dump = Path(temp)/"elf.bin"
            subprocess.run(["arm-none-eabi-objcopy","-O","binary",str(a.elf),str(dump)],check=True)
            unpadded = dump.read_bytes()
        need(unpadded == raw[:BIN_LEN], "ELF binary does not match UF2 prefix")
        syms = {}
        for line in subprocess.check_output(["arm-none-eabi-nm","-S",str(a.elf)],text=True).splitlines():
            p=line.split()
            if len(p)==4:
                syms[p[3]]=int(p[0],16),int(p[1],16)
        pieces=[]
        for name,sz in (("p1_device_descriptor",18),("p1_config_descriptor",127)):
            addr, n = syms[name]
            need(n == sz and BASE <= addr <= BASE+BIN_LEN-n, f"bad symbol {name}")
            pieces.append(unpadded[addr-BASE:addr-BASE+n])
            print(f"{name}: linked ELF 0x{addr:08x}, {n} bytes")
        need(b"".join(pieces)==d, "ELF descriptor symbols differ from exact staged descriptor bytes")
    if a.bin:
        need(pinned(a.bin,BIN)==raw[:BIN_LEN],"Builder BIN does not match addressed prefix")
    print(f"UF2 {UF2}; {C} contiguous RP2040 family blocks of {PAGE} bytes, file={len(file)}")
    print(f"Addressed and stock -v payload [0x{BASE:08x},0x{BASE+len(raw):08x}): {len(raw)} bytes SHA-256 {sha(raw)}")
    print(f"BIN {BIN_LEN} bytes through 0x{BASE+BIN_LEN-1:08x}; verified UF2 includes 132 zero pads")
    print("Source-derived stock erase/program: sectors 0..5 only, range [0x10000000,0x10006000), extra sector tail 0 bytes")
    print(f"Manifest {MANIFEST}; descriptor device+config {DESC} exactly matches frozen 18+127 bytes")
    print("Offline source/range/provenance only; no device opened and no measured live geometry/readback.")


if __name__ == "__main__":
    main()
