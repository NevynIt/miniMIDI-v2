#!/usr/bin/env python3
"""T058: exact T043 old-prefix through one marker; native use separately released.
After the marker the observer never opens a fresh endpoint or sends a command.
"""
import argparse
import errno
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import stat
import sys
import time

BASE = "d125ceb4f7e6cd299f3da0194deb32f9d94fb58cb46cc5fdf92e51d1b303bb0a"
UF2 = "5f37d94b0c33a058fa5bbfa8e1aa5d92a8ce8036f466785df9767a47af8dbebf"
ELF = "56de8bc0d96f394d3e108040e8fa1684153e2c5c7d8d4ef41899ea377108fb98"
MANIFEST = "e2c0c342a00aa51c13644b55f1eaa7af6398b95abcf9c684ec0d0c87e64e2e72"
DESC = "83a5b9990d28bdf526187de642b5b50591378deae03ebd9c2e96bc50ffb95dfb"
RAM = "f8493dc5f9396496306347230fcdc21fe330dc2d04cd99e12b82125337ce1fd8"
PROFILE = dict(path="3-1",vid="cafe",pid="4009",bcdDevice="0202",config=1,
               serial="5044187858B16B0C",product="MiniMIDI V2 Reentry YD r2v2")
CANDIDATE = dict(build="T057-907b644dc8dd",source="T054-907b644dc8dd",uf2Sha256=UF2,nativeElfSHA256=ELF,
                 buildManifestSHA256=MANIFEST,descriptorSHA256=DESC,restoreRamLayoutSHA256=RAM)


def need(ok,message):
    if not ok:
        raise ValueError(message)


def data(path,digest):
    b=Path(path).read_bytes()
    need(hashlib.sha256(b).hexdigest()==digest,f"wrong SHA-256 for {path}")
    return b


def load(path,digest,name):
    data(path,digest)
    s=importlib.util.spec_from_file_location(name,path)
    m=importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m


def inputs(base,args):
    spec=base.inputs(args.release,args.oracle)
    # First validate unchanged T042's original T029 protocol binding. T057
    # qualifies that same pre-cut protocol; neither v1 source nor oracle changes.
    base.amendment(args.amend_release,args.amend_json,args.amend_doc)
    m=json.loads(data(args.manifest,MANIFEST))
    need(m["build"]==CANDIDATE["build"] and m["candidate"]==CANDIDATE["source"] and
         m["uf2SHA256"]==UF2 and m["elfSHA256"]==ELF and m["usbDescriptors"]["sha256"]==DESC and
         m["restoreRAMLayout"]["sha256"]==RAM,"verified build manifest link differs")
    desc=data(args.descriptors,DESC)
    need(len(desc)==185 and desc[12:14]==bytes.fromhex("0202"),"wrong r2v2 descriptor")
    return spec,desc


def new_plan(base,meta,spec,desc):
    need(meta["candidate"]==CANDIDATE and meta["profile"]==PROFILE,"not exact r2v2 candidate")
    need(all(meta["refs"][k] is None for k in ("loadLifecycleControl","hostEvents","hostCoverage")),
         "T058 no qualified lifecycle source")
    # Only profile and candidate validation change in base; transport, sequence,
    # and readiness/clock guards remain exact T043 implementations.
    base.PROFILE=PROFILE
    base.UF2_SHA=UF2
    p=base.make_plan(meta,spec)
    old=p["steps"]
    cut=[i for i,x in enumerate(old) if x["kind"]=="cut"]
    need(len(cut)==1 and old[cut[0]-1]["txHex"]==base.MARKER,"frozen semantic marker/cut mismatch")
    p["steps"]=old[:cut[0]+1]
    p.update(collectorVersion="T058-v1",sourceT043SHA256=BASE,scope="pre-cut-through-marker-and-passive-liveness-only",
             linkedDescriptorHex=desc.hex())
    return p


class ObservationFinished(Exception):
    """Stop the exact base executor after cut, before it creates any new Transport."""


def observer(base,desc,backend_cls):
    class LivenessBackend(backend_cls):
        def passive_fresh(self,actual):
            root=base.PORT_SYS.resolve(strict=True)
            need(str(root)==actual["devPath"] and root.stat().st_ino==actual["inode"],"fresh parent drift")
            raw=(root/"descriptors").read_bytes()
            need(raw==desc,"fresh exact linked descriptor mismatch")
            bus,addr=int(actual["busnum"]),int(actual["devnum"])
            node=Path(f"/dev/bus/usb/{bus:03d}/{addr:03d}")
            n=node.lstat()
            rdev=[os.major(n.st_rdev),os.minor(n.st_rdev)]
            need(stat.S_ISCHR(n.st_mode) and (root/"dev").read_text().strip()==f"{rdev[0]}:{rdev[1]}",
                 "fresh char node not the matching 3-1 usbfs node")
            names={}
            for i,want in ((0,b"Diagnostics"),(2,b"Music")):
                q=(root/f"3-1:1.{i}").resolve(strict=True)
                need(q.parent==root,"fresh interface wrong parent")
                v=(q/"interface").read_bytes()
                need(v.rstrip(b"\n")==want,"fresh interface string differs")
                names[str(i)]=dict(path=str(q/"interface"),actualHex=v.hex())
            need(base.active_sysfs()==actual and node.lstat().st_ino==n.st_ino,"fresh identity changed during read")
            return dict(localParent=actual,descriptorHex=raw.hex(),strings=names,
                        usbfsChar=dict(path=str(node),stDev=n.st_dev,inode=n.st_ino,rdev=rdev),passiveOnly=True)

        def cut(self,old,tx,plan):
            r=self.r; z=r["cut"]; j=z["markerFrame"]; f=r["frames"][j]
            need(j==len(r["frames"])-1 and f["hex"]==base.MARKER and f["direction"]=="TX" and
                 f["role"]=="midi" and f["epoch"]==old["epoch"]==1 and f["transferred"]==3,"wrong semantic marker")
            io=r["io"][f["segments"][-1]["ioIndex"]]
            need(io["op"]=="write" and io["count"]==3 and io["actualHex"]==base.MARKER,"wrong raw marker receipt")
            z.update(markerUs=f["us"],markerWriteReturnUs=io["us"],deadlineUs=io["us"]+plan["bounds"]["addUs"],
                     localSamples=[],observationSource="cached sysfs/usbfs only, not authoritative USB events")
            r["oldPrefixMatched"]=True
            absent=False; pollseen=set()
            while base.us()<=z["deadlineUs"]:
                self.drain()
                a=base.active_sysfs()
                z["localSamples"].append(dict(us=base.us(),**a))
                if not absent and a["state"]=="absent":
                    z["firstAbsentUs"]=z["localSamples"][-1]["us"]
                    try:
                        tx.inspect_cut("marker-to-old-close",pollseen)
                    except OSError as e:
                        if e.errno not in (errno.EIO,errno.ENODEV,errno.ESHUTDOWN):
                            raise
                        z["expectedOldCloseError"]=str(e)
                    self.close(old,"old 3-1 absent after one-shot marker")
                    need(all("closeUs" in x and not x.get("closeError") for x in old["handles"].values()),"old close failed")
                    z["oldClosedUs"]=max(x["closeUs"] for x in old["handles"].values())
                    absent=True
                elif a["state"]=="present":
                    if not absent:
                        base.check_local(a,old["generation"])
                        need(a["inode"]==old["localParent"]["inode"],"new parent without a sampled old departure")
                        tx.inspect_cut("marker-wait-old",pollseen)
                    else:
                        need(a["busnum"]=="3" and a["idVendor"]==PROFILE["vid"] and a["idProduct"]==PROFILE["pid"],
                             "wrong same-port replacement after marker")
                        need((a["serial"],a["product"],a["devPath"])==(PROFILE["serial"],PROFILE["product"],old["localParent"]["devPath"]),
                             "wrong same-port identity after marker")
                        need(a["inode"]!=old["localParent"]["inode"],"old instance reappeared without a fresh identity")
                        if a["bConfigurationValue"]=="1":
                            z["configuredSampleUs"]=z["localSamples"][-1]["us"]
                            try:
                                detail=self.passive_fresh(a)
                            except FileNotFoundError as e:
                                z.setdefault("projectionPending",[]).append(dict(us=base.us(),error=str(e)))
                            else:
                                z["fresh"] = detail
                                z["freshSeenUs"] = base.us()
                                need(z["freshSeenUs"]<=z["deadlineUs"],"fresh parent verified after absolute window")
                                r["hostLiveness"]="DEPARTURE_AND_FRESH_CONFIGURED_PARENT"
                                raise ObservationFinished()
                time.sleep(min(plan["bounds"]["localPollUs"],max(0,z["deadlineUs"]-base.us()))/1_000_000)
            r["hostLiveness"]=("DEPARTED_CONFIGURED_SEEN_NOT_VERIFIED" if "configuredSampleUs" in z else
                               "DEPARTED_NO_CONFIGURED_RETURN" if absent else "OLD_DEPARTURE_NOT_OBSERVED")
            raise ObservationFinished()
    return LivenessBackend


def execute(base,p,spec,backend,receipt):
    receipt.update(collectorVersion="T058-v1",oldPrefixMatched=False,hostLiveness="NOT_REACHED",
                   postCutAppWrites=0,postCutAppOpens=0,normalJ4Attempted=False)
    try:
        base.execute(p,spec,backend,receipt)
    except ObservationFinished:
        pass
    if "markerFrame" in receipt["cut"]:
        marker=receipt["frames"][receipt["cut"]["markerFrame"]]
        index=marker["segments"][-1]["ioIndex"]
        then=receipt["io"][index]["us"]
        receipt["postCutAppWrites"]=sum(x["op"]=="write" for x in receipt["io"][index+1:])
        receipt["postCutAppOpens"]=sum(a["startUs"]>=then for e in receipt["epochs"] for a in e["openAttempts"])
        receipt["normalJ4Attempted"]=any(x.get("stage")=="J4" for x in receipt["io"])
        if receipt["postCutAppWrites"] or receipt["postCutAppOpens"] or receipt["normalJ4Attempted"]:
            receipt["errors"].append("post-cut wire/open action outside T058 scope")
    if receipt["errors"]:
        receipt["hostLiveness"]="STOPPED_ON_GUARD_OR_IO"
    return receipt


def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument("--native-authorized",action="store_true")
    for x in ("base","t007-helper","release","oracle","amend-release","amend-json","amend-doc","manifest","descriptors","meta"):
        a.add_argument("--"+x,required=True)
    arg=a.parse_args()
    need(arg.native_authorized,"native mode requires separate authorization")
    base=load(arg.base,BASE,"t043_exact")
    spec,desc=inputs(base,arg)
    p=new_plan(base,json.loads(Path(arg.meta).read_text()),spec,desc)
    helper=load(arg.t007_helper,base.T007_SHA,"t007_exact")
    print(json.dumps(dict(kind="plan",plan=p,us=base.us())),flush=True)
    r=base.empty_receipt()
    b=observer(base,desc,base.NativeBackend)(helper,r,p)
    execute(base,p,spec,b,r)
    print(json.dumps(r,separators=(",",":")),flush=True)
    return 0 if r["hostLiveness"]=="DEPARTURE_AND_FRESH_CONFIGURED_PARENT" and not r["errors"] else 1


if __name__=="__main__":
    try:
        sys.exit(main())
    except (OSError,ValueError,TypeError,KeyError) as e:
        print(json.dumps(dict(kind="error",error=str(e))),flush=True)
        sys.exit(2)
