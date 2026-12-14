"""Offline cross-check: synthetic collector's raw payloads vs exact T034 byte oracle."""
from hashlib import sha256
from pathlib import Path
import json
import runpy

expected=runpy.run_path("T034-samples.py")["burst"]
manifest=json.loads(Path("T034-release.json").read_text())
case=None
g={}
out=[]
names={"clean-P-A-B-no-reopen","clean-P-A-R-S-final-block"}
nverdict=0
for text in Path("t038-selftest.jsonl").read_text().splitlines():
    p=json.loads(text)
    if p["kind"]=="synthetic-case":
        if case in names:
            Path("t038-example-"+("blocked" if case.startswith("clean-P-A-B") else "restart")+".jsonl").write_text("\n".join(out)+"\n")
        case=p["label"]
        out=[]
        g={}
    out.append(text)
    if p["kind"]=="verdict": nverdict+=1
    if case not in names: continue
    if p["kind"]=="plan":
        assert p["syntheticOnly"] and len(p["tags"])==len(set(p["tags"]))==48 and min(p["tags"])>0
    if p["kind"]=="iso-submit":
        g[p["burstId"]]=(p["epoch"],[])
    if p["kind"]=="iso-slot":
        e,parts=g[p["burstId"]]
        assert p["packetStatus"]==0 and p["slot"]==len(parts) and p["offset"]==len(parts)*96
        assert p["actualLength"]==p["capturedLength"]==p["requested"]==96
        parts.append(bytes.fromhex(p["hex"]))
    if p["kind"]=="verdict":
        for i,(epoch,packets) in g.items():
            b=b"".join(packets)
            assert len(packets)==64 and b==expected(epoch)
            assert sha256(b).hexdigest()==manifest["expected6144ByteBurstSHA256"][str(epoch)]
            print(case, "burst", i, "epoch", epoch, "matched independent frozen bytes and SHA-256", sha256(b).hexdigest())
print("Synthetic cases:", nverdict)
assert nverdict==17
