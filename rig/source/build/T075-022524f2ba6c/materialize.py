from hashlib import sha256
import json
from pathlib import Path
import os,sys
share,src,name=Path(os.environ["SHARE"]),Path(os.environ["SRC"]),os.environ["CAND"]
def digest(raw): return sha256(raw).hexdigest()
def pairs(items):
    result={}
    for k,v in items:
        assert k not in result,k
        result[k]=v
    return result
raw=(share/f"integrator/{name}-filemap.json").read_bytes()
assert digest(raw)=="25f305b6276d1143bb1b29ec406ec7c7d82d2745244faff53d1cd9ce7a868c10"
m=json.loads(raw,object_pairs_hook=pairs)
sums=(share/m["checksum"]).read_bytes()
assert digest(sums)=="022524f2ba6c7ced61bb8333877648b6789f775b8cf0ed01cd98b5f7b8cf1df4"==m["id"]
assert len(m["parts"])==6 and len(m["entries"])==33==m["num"]
expected={}
for e in m["entries"]:
    path=Path(e["scratch"])
    assert not path.is_absolute() and ".." not in path.parts and path.parts[0]=="firmware" and path not in expected
    expected[path]=e
assert list(expected)==sorted(expected,key=lambda p:p.as_posix())
assert sums=="".join(f'{e["sha256"]}  {e["scratch"]}\n' for e in m["entries"]).encode()
content={}
for role,part in m["parts"].items():
    b=(share/part["path"]).read_bytes()
    assert digest(b)==part["sha256"] and len(b)==part["bytes"],role
    for path,t in json.loads(b,object_pairs_hook=pairs).items():
        p=Path(path); data=t.encode()
        assert p not in content and p in expected and expected[p]["part"]==role,p
        assert digest(data)==expected[p]["sha256"],p
        content[p]=data
assert content.keys()==expected.keys()
C=Path("firmware/contracts")
def verify_entry(p,sha): assert digest(content[p])==sha,p
verify_entry(C/"T069-release.json",m["contractReleaseSHA256"])
rel=json.loads(content[C/"T069-release.json"])
for setname in ("files","inherited","precedents"):
    for p,s in rel[setname].items(): assert digest((share/p).read_bytes())==s,p
verify_entry(C/"T070-source-map.json",m["deviceOwnerMapSHA256"])
verify_entry(C/"T072-overlay-receipt.json",m["mergedOverlayReceiptSHA256"])
owner=json.loads(content[C/"T070-source-map.json"]); env=json.loads(content[C/"T072-overlay-receipt.json"])
for r in owner["files"]+owner["contracts"]: verify_entry(Path(r["scratch"]),r["sha256"])
o=owner["overlay"]
assert env["files"]==o["paths"]
patch=Path("firmware/modules/usb_device/pcm1g/tinyusb.patch")
assert digest(content[patch])==m["mergedPatchSHA256"]==env["patch_sha256"]==o["sha256"]
assert content[patch]==(share/o["path"]).read_bytes()
src.mkdir()
for path,data in content.items():
    out=src/path
    out.parent.mkdir(parents=True,exist_ok=True)
    with out.open("xb") as f:f.write(data)
ev=Path(os.environ["JOB"])/"evidence"
(ev/"filemap.json").write_bytes(raw)
(ev/"source.sha256").write_bytes(sums)
print(f"{name}: 33 exactly mapped inputs in six parts; owner, oracle, replay agreed")
