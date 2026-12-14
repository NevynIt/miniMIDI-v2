#!/usr/bin/env python3
"""Candidate-bound once-only PCM runner. No firmware write/reset, no USB in file audit."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import sys
import time

ELF="2b03c80ad5ad18e73e8bb1df6e2f6e516966e4549b2a17796d8963aabadee126"
PAYLOAD="d64d08a07b31944ace4e3469fcac957c159c18f9199b36cc6ef289a0dd809340"
SNAP="33d56d2bf91a1e1c997ca2e4532556ea9206c37b04e0dc0f8cdb312575fa0438"
FOOT=dict(start=0x10000000,verifyEnd=0x10008f00,verifyBytes=36608,writeEnd=0x10009000,
          sectors=9,unverifiedZeroTailBytes=256)
ZERO="f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a"

def sha(b): return hashlib.sha256(b).hexdigest()
def need(x,e):
    if not x: raise ValueError(e)
def pin(p,s):
    b=Path(p).read_bytes()
    need(sha(b)==s,f"wrong file digest: {p}")
    return b
def event(kind,**x):
    print(json.dumps(dict(kind=kind,us=time.monotonic_ns()//1000,**x),separators=(",",":")),flush=True)

def writer_gate(b):
    rows=[l.strip() for l in b.decode("utf8","strict").replace("\r","\n").splitlines() if l.strip()]
    need(rows and rows[-1]=="OK","writer missing final OK")
    progress=[]
    for l in rows[:-1]:
        a=re.fullmatch(r"(Loading into Flash|Verifying Flash):[ ]*\[[= ]+\][ ]*([0-9]{1,3})%",l)
        need(a is not None,f"unexpected writer diagnostic: {l}")
        progress.append((a[1],int(a[2])))
    load=[v for k,v in progress if k=="Loading into Flash"]
    verify=[v for k,v in progress if k=="Verifying Flash"]
    need(load and verify and load==sorted(load) and verify==sorted(verify) and load[-1]==verify[-1]==100
         and [k for k,_ in progress]==["Loading into Flash"]*len(load)+["Verifying Flash"]*len(verify),
         "writer progress not exact ordered clean 100%/100%")

def primary(path,digest):
    p=json.loads(pin(path,digest))
    need(type(p["exit_code"]) is int and p["exit_code"]==0 and
         p["timed_out"] is False and p["truncated"] is False,
         "unexpected/unclean outer primary runner status")
    return [json.loads(l) for l in p["output"].splitlines() if l.startswith("{")]

def one(rows,kind):
    filtered=[z for z in rows if z["kind"]==kind]
    need(len(filtered)==1,f"not exactly one {kind} checkpoint in original")
    return filtered[0]

def admit(a,plan):
    r=json.loads(pin(a.boot,a.boot_sha256))
    need(r["schema"]=="T075-reviewed-verify-boot-v1" and r["candidate"]==plan["candidate"] and
         r["footprint"]==plan["footprint"]==FOOT,"boot handoff is not the exact candidate/footprint")
    # Hashes must refer to the unchanged, separately accepted originals.
    need(r["writer"]["clean"] is True and r["reset"]["clean"] is True,"reviewed load/boot absent")
    writer_gate(pin(a.writer_log,r["writer"]["rawSHA256"]))
    load=primary(a.writer_primary,r["writer"]["primarySHA256"])
    lp=one(load,"phase")
    lv=one(load,"verified-load-only")
    addr=str(r["rom"]["devnum"])
    pc=[z["argv"] for z in load if z["kind"]=="command" and len(z["argv"])>1 and z["argv"][1]=="load"]
    need(lp["candidate"]==plan["candidate"] and lv["footprint"]==FOOT and lv["writerSHA256"]==r["writer"]["rawSHA256"] and
         str(lv["romAddress"])==addr and len(pc)==1 and Path(pc[0][0]).name=="picotool" and
         pc[0][1:3]==["load","-v"] and pc[0][4:]==["--bus","3","--address",addr,"--vid","0x2e8a"],
         "load original not the exact candidate/bounds/fresh-ROM writer")
    reset=pin(a.reset_log,r["reset"]["rawSHA256"]).decode("utf8","strict")
    need(reset.count("serial=5044466888A8CC1C")==1 and reset.splitlines().count("shutdown command invoked")==1
         and not re.search(r"^Error|failed|unable|cannot|lockup",reset,re.I|re.M),"unclean guarded reset console")
    boot=primary(a.boot_primary,r["reset"]["primarySHA256"])
    bp=one(boot,"phase")
    bv=one(boot,"fresh-boot-only")
    cmd=one(boot,"command")["argv"]
    exact=["/usr/bin/openocd","-c","noinit","-f","/usr/share/openocd/scripts/interface/cmsis-dap.cfg",
           "-c","adapter serial 5044466888A8CC1C","-f","/usr/share/openocd/scripts/target/rp2040.cfg",
           "-c","adapter speed 1000","-c","gdb_port disabled","-c","tcl_port disabled","-c","telnet_port disabled",
           "-c","init","-c","reset run","-c","shutdown"]
    need(bp["writerSHA256"]==r["writer"]["rawSHA256"] and cmd==exact and bv["identity"]==r["binding"],
         "boot primary not the exact separate reset and selected fresh passive binding")
    y,z=(r["binding"][k] for k in ("yd","zero"))
    f=y["fields"]; p=z["fields"]
    addr=f["devnum"]; ad=int(addr)
    need(addr==str(ad) and 1<=ad<=127 and addr not in ("70",str(r["rom"]["devnum"])) and
         y["sysInode"] not in (1442717,r["rom"]["sysInode"]) and y["usbfsInode"]!=2980 and
         y["descriptorHex"]==plan["descriptorHex"] and Path(y["path"]).parts[-2:]==("usb3","3-1") and
         tuple(f[k] for k in ("busnum","idVendor","idProduct","bConfigurationValue","product","serial","speed","manufacturer"))==
            ("3","cafe","4009","1","MiniMIDI V2 PCM IN YD p1g1","5044187858B16B0C","12","MiniMIDI") and
         y["usbfsPath"]==f"/dev/bus/usb/003/{ad:03d}" and y["rdev"]==f["dev"]==f"189:{255+ad}",
         "wrong fresh app identity/binding")
    need(Path(z["path"]).parts[-2:]==("usb3","3-2") and
         (z["sysDev"],z["sysInode"],z["usbfsDev"],z["usbfsInode"],z["rdev"],z["usbfsPath"])==
             (158,458308,7,2425,"189:297","/dev/bus/usb/003/042") and
         tuple(p[k] for k in ("busnum","devnum","idVendor","idProduct","product","serial","bConfigurationValue"))==
             ("3","42","2e8a","000c","Debugprobe on Pico (CMSIS-DAP)","5044466888A8CC1C","1") and
         sha(bytes.fromhex(z["descriptorHex"]))==ZERO,"wrong unchanged Zero")
    need(all(type(y[k]) is int and y[k]>0 for k in ("sysDev","sysInode","usbfsDev","usbfsInode")),
         "unusable exact instance ids")
    return r

def main():
    p=argparse.ArgumentParser()
    p.add_argument("mode",choices=("audit-files","audit-handoff","one-owner-authorized"))
    p.add_argument("--payload",required=True)
    p.add_argument("--runner",required=True)
    for k in ("boot","boot-sha256","writer-log","writer-primary","reset-log","boot-primary","snapshot-source","job"):
        p.add_argument("--"+k)
    p.add_argument("--accept-usbfs-exit-effects",action="store_true")
    a=p.parse_args()
    plan=json.loads(pin(a.payload,PAYLOAD)); pin(a.runner,ELF)
    if a.mode=="audit-files":
        event("exact-file-only",runnerSHA256=ELF,payloadSHA256=PAYLOAD,candidate=plan["candidate"],footprint=FOOT)
        return
    need(all(getattr(a,k) for k in ("boot","boot_sha256","writer_log","writer_primary","reset_log","boot_primary")),
         "missing reviewed raw load/boot provenance")
    r=admit(a,plan)
    if a.mode=="audit-handoff":
        event("exact-handoff-file-only",bootSHA256=a.boot_sha256); return
    need(a.accept_usbfs_exit_effects and a.snapshot_source and a.job,
         "no accepted process-exit effects/boot guard/once-only job")
    job=Path(a.job)
    job.mkdir(mode=0o700)  # Unique for this one approved attempt. Never recreate/resume.
    pin(a.snapshot_source,SNAP)
    snap=runpy.run_path(a.snapshot_source)["identity_snapshot"]
    # Read-only sysfs + char-node lstat only; no EP0/API check here.
    t=time.monotonic_ns()//1000
    before={k:snap(port) for k,port in (("yd","3-1"),("zero","3-2"))}
    need(before==r["binding"]=={k:snap(port) for k,port in (("yd","3-1"),("zero","3-2"))},
         "current candidate/Zero changed from exact reviewed verified boot")
    event("admitted-boot-binding",bootSHA256=a.boot_sha256,runnerSHA256=ELF,
          startUs=t,endUs=time.monotonic_ns()//1000,observed=before,
          noReprobeOrExplicitClaimCleanup=True,processExitMayReleaseClaims=True)
    yd=before["yd"]
    can=plan["candidate"]
    cmd=[str(Path(a.runner).resolve()),"--candidate-once-after-reviewed-boot",yd["fields"]["devnum"],
         can["build"],can["uf2SHA256"],can["manifestSHA256"],a.boot_sha256,
         *(str(yd[k]) for k in ("sysDev","sysInode","usbfsDev","usbfsInode"))]
    pin(cmd[0],ELF)
    os.execv(cmd[0],cmd)

if __name__=="__main__":
    try: main()
    except (OSError,ValueError,TypeError,KeyError) as e:
        event("stop",error=f"{type(e).__name__}: {e}")
        sys.exit(2)
