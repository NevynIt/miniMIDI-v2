#!/usr/bin/env python3
"""Offline decode of exact native raw addressed words; no device operations."""
import json,re,struct,sys
from pathlib import Path
w=Path(sys.argv[1]).read_text()
m=json.loads(Path(sys.argv[2]).read_text())
r=m["restore"]
got={1:{},2:{}}
for n,addr,c,t,vals in re.findall(r"^T061_WORDS ([12]) (0x[0-9a-f]+) (\d+) wall_us=(\d+) (.+)$",w,re.M):
    n,c,t=int(n),int(c),int(t)
    v=[int(x,0) for x in vals.split()]
    assert len(v)==c and addr not in got[n]
    got[n][addr]=(v,t)
assert set(got[1])==set(got[2])=={"0x20002b1c","0x20001990","0x200018a8"}
assert all(got[1][k][0]==got[2][k][0] and got[2][k][1]>=got[1][k][1] for k in got[1])
assert got[1]["0x20002b1c"][0]==[0x20001110]
assert got[1]["0x20001990"][0]==[0xc1496239,0x7636d197]
words=got[1]["0x200018a8"][0]
assert len(words)==r["alignedWindowWords"]==58
assert words[:2]==[0xc1496239,0x7636d197] and words[28:30]==[0x31525352,1]
b=struct.pack("<58I",*words)
values={}
for key,f in r["fields"].items():
    off,n=f["offset"],f["bytes"]
    if n in (4,8): values[key]=int.from_bytes(b[off:off+n],"little")
    else:
        assert key in ("before","after") and n==24
        values[key]={name:int.from_bytes(b[off+s["offset"]:off+s["offset"]+4],"little") for name,s in r["busSampleFields"].items()}
d={f"{k}_minus_off_us":values[k]-values["off_us"] for k in ("attempt_us","returned_us","j_us") if values[k] and values["off_us"]}
print(json.dumps(dict(wordsRead=122,sampledBytes=488,deviceTokenHex=f"{values['token']:016X}",rawRSR1Hex=b.hex(),
                      sampleGapWallUs=got[2]["0x200018a8"][1]-got[1]["0x200018a8"][1],values=values,
                      computedDeltas=d),indent=2))
