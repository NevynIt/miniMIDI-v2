"""R83 wire record. Prove native/WASM against the R47 lines, then check every YD reply."""
from pathlib import Path
from itertools import zip_longest
import json
import struct

BUILD=Path(__file__).resolve().parents[1]/"build/r83"
NAMES=list(json.loads((BUILD/"lines.json").read_text()))
KEYS=("magic serial run width render frames words error blocks misses firstLate worst at seq seqAt seqLate "
      "regular regularAt regularLate copy move load stack timer pcm nonzero peak clips active traceHash checksum").split()
HEAD=struct.Struct("<31I")
TAGS=["","midi","notices","cues","bars","pulses","states","moves","rows","opening","held","take"]
def check(ok,why):
    if not ok:
        raise ValueError(why)
def digest(words):
    h=2166136261
    for v in words:
        h=((h^v)*16777619)&0xffffffff
    return h
def header(data):
    v=HEAD.unpack_from(data)
    s=dict(zip(KEYS,v,strict=True))
    check(s["magic"]==0x52383301 and digest(v[:-1])==s["checksum"],"Header integrity")
    check(s["error"]==0 and 0<s["words"]<=5200,f"Device flags, trace size {s}")
    return s
def decode(data):
    s=header(data)
    check(len(data)==HEAD.size+s["words"]*4,"Truncated trace")
    raw=struct.unpack_from("<%dI"%s["words"], data, HEAD.size)
    check(digest(raw)==s["traceHash"],"Trace integrity")
    result={k:[] for k in TAGS[1:]}
    def byte4(n):return list(n.to_bytes(4,"little"))
    def signed(n):return n if n<128 else n-256
    i=0
    while i<len(raw):
        tag=raw[i]>>24
        at=raw[i]&0xffffff
        n=(0,2,2,2,2,1,5,2,3,43,2,5)[tag]
        x=raw[i+1:i+n+1]
        i+=1+n
        if tag==1:
            tr,port,*_=byte4(x[0])
            row=[at,tr,*byte4(x[1]),port]
        elif tag==6:
            status,armed,rec,rev=byte4(x[2])
            run,clock,halo,pending=byte4(x[3])
            row=[at,*x[:2],status,signed(armed),signed(rec),rev,run,clock,halo,signed(pending),x[4]]
        elif tag==8:
            row=[x[0],*byte4(x[1]),x[2]]
        elif tag==9:
            result["opening"]=[at,*x]
            continue
        elif tag==10:
            row=[at,*byte4(x[0]),*byte4(x[1])[:2]]
        elif tag==11:
            tr,port,kind,_=byte4(x[2])
            row=[x[0],at,x[1],tr,*byte4(x[3]),port,signed(kind),x[4]]
        else:
            row=[at,*x]
        result[TAGS[tag]].append(row)
    check(i==len(raw),"Bad record")
    return s,result

def compare(name,got,want):
    for k in TAGS[1:]:
        for i,(a,b) in enumerate(zip_longest(got[k],want[k])):
            if a!=b:
                raise ValueError(f"{name} first discrepancy in {k}[{i}] observed {a}, expected {b}")

def reference():
    legacy=json.loads((BUILD/"reference.json").read_text())
    refs={}
    for i,name in enumerate(NAMES):
        for w in (32,48,64):
            for render in (0,1):
                data=(BUILD/f"{name}-{w}-{render}.ref").read_bytes()
                s,trace=decode(data)
                compare(name,trace,legacy[name])
                key=(i,w,render)
                check((s["run"],s["width"],s["render"])==key,"Stale reference")
                refs[key]=data
    return refs

def measured(data,key,ref,serial):
    s,trace=decode(data)
    expected,rows=decode(ref)
    check((s["run"],s["width"],s["render"])==key and s["serial"]==serial,"Wrong reply")
    check(624650<=s["timer"]<=625350 and 0<s["stack"]<16384,"Timer or stack guard")
    compare(NAMES[key[0]],trace,rows)
    check(data[HEAD.size:]==ref[HEAD.size:],"Different callback interleaving")
    for k in ("frames","words","blocks","pcm","nonzero","peak","clips","active","traceHash"):
        check(s[k]==expected[k],f"{key} first mismatch {k} {s[k]} != {expected[k]}")
    budget=s["width"]*125000//48
    for peak,late in [("worst","misses"),("regular","regularLate"),("seq","seqLate")]:
        check((s[peak]>budget)==bool(s[late]),f"Deadline accounting {peak}")
    check(0<s["seq"]<=s["worst"] and s["misses"]>=s["seqLate"],"Timer order")
    return s

if __name__=="__main__":
    print(len(reference()),"integrated cases agree with the original R47 interpreters")
