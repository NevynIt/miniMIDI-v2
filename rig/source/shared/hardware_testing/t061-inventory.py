#!/usr/bin/env python3
"""Check cached exact T060 post-cut parent and Zero; no endpoint opens."""
import json
import runpy
import sys
import time
from pathlib import Path

kind,cap,orig,source,linked,out=sys.argv[1:]
def need(ok,message):
    if not ok: raise ValueError(message)
def read(r): return [json.loads(x) for x in Path(r).read_text().splitlines()]
start=time.monotonic_ns()//1000
r=next(x for x in read(cap) if x["kind"]=="receipt")
fresh=r["cut"]["fresh"]
original=next(x for x in read(orig) if x["kind"]=="after")
check=runpy.run_path(source)
z,y=(check["snapshot"](p) for p in ("3-2","3-1"))
doc=dict(phase=kind,startUs=start,endUs=time.monotonic_ns()//1000,zero=z,yd=y)
print(json.dumps(doc),flush=True)
need(z==original["zero"],"Zero differs from checked original")
need(r["oldPrefixMatched"] and r["hostLiveness"]=="DEPARTURE_AND_FRESH_CONFIGURED_PARENT" and
     not r["postCutAppOpens"] and not r["postCutAppWrites"],"not approved prior scoped liveness")
old=fresh["localParent"]
c=fresh["usbfsChar"]
need(y["state"]=="present" and (y["fsDev"],y["inode"],y["nodeDev"],y["nodeInode"],y["nodeRdev"],y["node"],y["path"])==
     (158,1409138,7,2952,"189:323","/dev/bus/usb/003/068",old["devPath"]),"current exact T060 post-cut projection differs")
need((y["inode"],y["nodeDev"],y["nodeInode"],y["node"],y["nodeRdev"])==
     (old["inode"],c["stDev"],c["inode"],c["path"],":".join(map(str,c["rdev"]))),"recorded fresh identity differs")
for k in ("busnum","devnum","idVendor","idProduct","bConfigurationValue","serial","product"):
    need(y["fields"][k]==old[k],f"current exact post-cut T060 {k} changed")
need(y["fields"]["speed"]=="12" and y["descriptorHex"]==fresh["descriptorHex"]==Path(linked).read_bytes().hex(),"raw T057 descriptor changed")
root=Path(y["path"])
strings={}
for i,text in ((0,b"Diagnostics"),(2,b"Music")):
    sub=(root/f"3-1:1.{i}").resolve(strict=True)
    k=sub/"interface"
    b=k.read_bytes()
    need(sub.parent==root and b.rstrip(b"\n")==text and b.hex()==fresh["strings"][str(i)]["actualHex"],"fresh interface string changed")
    strings[str(i)]=dict(path=str(k),actualHex=b.hex())
need(check["snapshot"]("3-2")==z and check["snapshot"]("3-1")==y,"passive state drift across separate string reads")
Path(out).write_text(json.dumps(dict(doc,strings=strings))+"\n")
