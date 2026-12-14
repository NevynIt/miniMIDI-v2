#!/usr/bin/env python3
"""Generate the P1G1 descriptor/guard header from exact T069 + inherited T038 oracle."""
import hashlib, json, os, re, sys
from pathlib import Path
s=Path(os.environ["TINYRIG_SHARED"])
def H(b): return hashlib.sha256(b).hexdigest()
def pin(path,sha):
    b=path.read_bytes()
    if H(b)!=sha: raise ValueError(f"wrong pin {path}")
    return b
rel_sha="345a3e48387c8918b0e913e00290c7017045e0e380901280428368913ceca245"
rel=json.loads(pin(s/"architect/T069-release.json",rel_sha))
for k,v in (rel["files"]|rel["inherited"]).items():
    pin(s/k,v)
p1=json.loads((s/"architect/T034-pcm1.json").read_bytes())
gp="architect/T069-p1g1.json"
g=json.loads((s/gp).read_bytes())
h=pin(s/"hardware_testing/t038-frozen.h","877d80d39a156952b2fef1eb3f0700b989f05ce5acc01d26d5c6149b0553afaa").decode()
d=bytes.fromhex(g["deviceHex"])
cfg=b"".join(bytes.fromhex(r[1]) for r in g["configBlocks"])
assert len(d)==18 and len(cfg)==127 and cfg==b"".join(bytes.fromhex(r[1]) for r in p1["configBlocks"])
assert g["clockControls"]==p1["clockControls"]
assert g["grant"]["bmRequestType"]==0x40 and g["grant"]["bRequest"]==0x5e and g["grant"]["wIndex"]==513
assert g["guardRead"]["bmRequestType"]==0xc0 and g["guardRead"]["bRequest"]==0x51 and g["guardRead"]["wIndex"]==513
assert (g["grant"]["wLength"],g["guardRead"]["wLength"],g["hostGrantTimeoutMs"])==(0,128,250)
assert g["nextSetupHex"]=="01 0B 01 00 01 00 00 00"
assert g["expectedBytes"]==6144 and g["absoluteMaxGrantSetupToConsumeUsExclusive"]==250000
assert len(g["receiptLE32"])==32 and g["gateStates"]==["CLOSED","TRACKING","ELIGIBLE","SPENT","FAILED"]
assert g["firstFailure"][0]=="NONE" and g["epoch1P_SHA256"] in h
def arr(b):
    return "{ "+", ".join(f"0x{x:02x}" for x in b)+" }"
h=re.sub(r"(static const uint8_t p1_dev\[\] = ).*?;",lambda m:m[1]+arr(d)+";",h)
h=re.sub(r"(static const uint8_t p1_cfg\[\] = ).*?;",lambda m:m[1]+arr(cfg)+";",h)
h=re.sub(r"(static const char \*const p1_strings\[\] = ).*?;",
         lambda m:m[1]+"{ NULL, "+", ".join(json.dumps(g["strings"][str(i)]) for i in range(1,6))+" };",h)
zero=json.loads(pin(s/"hardware_testing/T067-boot-continuation-native/verified-boot.json",
 "369be5be774694fa0ce43e3377411a62e2924d0dbc75604ff640caf5690952ef"))["binding"]["zero"]
h+=f'\n#define G_RELEASE_SHA "{rel_sha}"\n#define G_ORACLE_SHA "{rel["files"][gp]}"\n'
h+=f'#define G_DESC_SHA "{H(d+cfg)}"\n#define G_BURST_SHA "{g["epoch1P_SHA256"]}"\n'
h+="enum {\n"+"\n".join(f"    G_{n}={i}," for i,n in enumerate(g["receiptLE32"]))+"\n};\n"
h+=f'static const uint8_t zero_desc[] = {arr(bytes.fromhex(zero["descriptorHex"]))};\n'
h+=f'#define G_ZERO_DESC_SHA "{H(bytes.fromhex(zero["descriptorHex"]))}"\n'
Path(sys.argv[1]).write_text("/* T071 T069 + T034/T038 file-only generation. */\n"+h)
