#!/usr/bin/env python3
"""Candidate-bound one-attempt launcher. No device action without separate release.

Stage pinned dependencies under an isolated directory; public CLI --audit reads
files only. --trial consumes a fresh independently approved admission pin.
No boot, USB control, USB FD, grant, detach, or recovery operations here.
"""
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import time

GUARD="fe7199db4df507ed7b420fd7d76e3c7c97211637792072e6081b4f2c8964fa8f"
DECODER="eb726537abb936ab4a99d20a2ff9f82a2093e1b2be27ede320418f94aa3a1ff8"
OLD_BOOT="0f33096ec355004eb26a6c0c4ebe7a35cab377a5928d69847acb0f769d551f47"
BOARD="5044187858B16B0C"
NAME="MiniMIDI V2 PCM IN YD p1d2"
PLAN="64824a737427f70f0cf025b4b4442213a4f8be96282f4e3b36be252b63a9591b"
DEPS=Path(__file__).resolve().parent

def need(ok,e):
    if not ok: raise ValueError(e)

def hexsha(s):
    return isinstance(s,str) and re.fullmatch(r"[a-f0-9]{64}",s) is not None

def exact(path,want):
    import hashlib
    need(hexsha(want),"missing approved file digest")
    b=path.read_bytes()
    need(hashlib.sha256(b).hexdigest()==want,f"file digest mismatch: {path.name}")
    return b

def module(f,h):
    p=DEPS/f
    b=exact(p,h)
    out={"__name__":"t091_component","__file__":str(p)}
    exec(compile(b,str(p),"exec"),out)
    return out

def emit(kind,**row):
    print(json.dumps(dict(kind=kind,us=time.monotonic_ns()//1000,**row),
                     separators=(",",":"),sort_keys=True),flush=True)

def files():
    m=module("t091-guard-v3.py",GUARD)
    d=module("t091-decode-v2.py",DECODER)
    plan,core,stock,parent=m["elf_inputs"](DEPS)
    return m,d,plan,core,stock,parent

def same_y_or_z(r,port):
    y=r["fields"]; raw=bytes.fromhex(r["descriptorHex"])
    n=int(y["devnum"])
    need(1<=n<=127 and str(n)==y["devnum"] and y["busnum"]=="3" and Path(r["path"]).parts[-2:]==("usb3",port)
         and y["speed"]=="12" and y["bConfigurationValue"]=="1"
         and r["usbfsPath"]==f"/dev/bus/usb/003/{n:03d}" and r["rdev"]==y["dev"]==f"189:{255+n}"
         and all(type(r[k]) is int and r[k]>0 for k in ("sysDev","sysInode","usbfsDev","usbfsInode")),
         f"invalid boot binding {port}")
    return y,raw

def approved(work,admission_sha,plan):
    # These are reviewed originals, not optimistic facts derived from current
    # sysfs. The externally pinned admission ties them to this one action.
    a=json.loads(exact(work/"admission.json",admission_sha))
    need(set(a)=={"schema","taskRelease","planSHA256","bootSHA256","writerPrimarySHA256","resetPrimarySHA256",
                   "reserveFrames","reserveBasisSHA256","subdevice"} and
         a["schema"]=="T091-p1d2-native-admission-v1" and a["planSHA256"]==PLAN and
         re.fullmatch(r"#[1-9][0-9]{0,8}",a["taskRelease"]) is not None and
         type(a["reserveFrames"]) is int and 1536<=a["reserveFrames"]<=48000 and
         a["subdevice"]==0 and type(a["subdevice"]) is int,"unreviewed reserve/one-shot admission")
    for filename,key in (("writer-primary.json","writerPrimarySHA256"),
                         ("reset-primary.json","resetPrimarySHA256"),("reserve-basis.txt","reserveBasisSHA256")):
        need(bool(exact(work/filename,a[key])),f"empty pinned {filename}")
    b=json.loads(exact(work/"boot-observed.json",a["bootSHA256"]))
    old=json.loads(exact(DEPS/"T076-boot-native"/"boot-observed.json",OLD_BOOT))
    p=plan["build"]
    keys=("sourceSHA256","elfSHA256","uf2SHA256","descriptorSHA256","packageSHA256")
    need(b["schema"]=="T089-p1d2-boot-observed-v1" and b["candidate"]=={k:p[k] for k in keys}
         and b["footprint"]==plan["footprint"] and b["writer"]["clean"] is b["reset"]["clean"] is True
         and b["writer"]["primarySHA256"]==a["writerPrimarySHA256"]
         and b["reset"]["primarySHA256"]==a["resetPrimarySHA256"],
         "no exact independently accepted candidate writer and separate boot")
    x=b["binding"]; yd=x["yd"]; z=x["zero"]
    need(set(x)=={"yd","zero"} and z==old["binding"]["zero"],"unapproved or changed Zero")
    same_y_or_z(z,"3-2")
    y,blob=same_y_or_z(yd,"3-1")
    need(tuple(y[k] for k in ("idVendor","idProduct","product","serial","manufacturer"))==
         ("cafe","4009",NAME,BOARD,"MiniMIDI") and len(blob)==145 and blob.hex()==p["descriptorHex"]
         and blob[12:14]==bytes.fromhex("0403"),"wrong configured p1d2 descriptor/strings")
    rom=b["rom"]
    inc=old["binding"]["yd"]
    need(type(rom["devnum"]) is int and 1<=rom["devnum"]<=127 and
         type(rom["sysInode"]) is int and rom["sysInode"]>0 and
         y["devnum"] not in (str(rom["devnum"]),inc["fields"]["devnum"]) and
         yd["sysInode"] not in (rom["sysInode"],inc["sysInode"]),
         "not fresh after exact prior image and ROM")
    return a,x

def child_names(p,limit):
    with os.scandir(p) as d:
        o=[]
        for i in d:
            need(len(o)<limit,f"bounded sysfs list exceeded: {p}")
            o.append(i.name)
    return sorted(o)

def attr(p):
    with p.open("rb") as f: b=f.read(129)
    need(len(b)<129 and b.endswith(b"\n"),f"missing/unbounded sysfs attribute {p}")
    return b[:-1].decode("ascii")

def sttuple(p,mode):
    s=p.lstat()
    need(mode(s.st_mode),f"unexpected projected type {p}")
    return (s.st_dev,s.st_ino)

def pcm_mapping(yd,subdevice):
    par=Path(yd["path"])
    interfaces={}
    for i,sc in enumerate(("01","02")):
        p=par/f"3-1:1.{i}"
        need(p.resolve(strict=True)==p,"different USB interface ancestry")
        inode=sttuple(p,stat.S_ISDIR)
        need(tuple(attr(p/k) for k in ("bInterfaceNumber","bInterfaceClass","bInterfaceSubClass","bInterfaceProtocol"))
             ==(f"{i:02x}","01",sc,"20"),"unexpected audio interface tuple")
        alias=p/"driver"
        aid=sttuple(alias,stat.S_ISLNK)
        resolved=alias.resolve(strict=True)
        dst=sttuple(resolved,stat.S_ISDIR)
        need(resolved==Path("/sys/bus/usb/drivers/snd-usb-audio"),"not exact kernel snd-usb-audio binding")
        # AS alt is intentionally not an identity invariant; use mapped
        # retained SRAM class-alt for the active claim, not this projection.
        interfaces[str(i)]=dict(path=str(p),inode=inode,driverLink=aid,driverTarget=dst,name=resolved.name)
    sound=par/"3-1:1.0"/"sound"
    cards=[n for n in child_names(sound,16) if re.fullmatch(r"card(?:0|[1-9][0-9]{0,3})",n)]
    need(len(cards)==1,"no unique capture card under matched AC0")
    card=cards[0]; n=int(card[4:]); p=sound/card
    need(n<=1024 and p.resolve(strict=True)==p,"invalid ALSA card mapping")
    entries=child_names(p,64)
    allpcm=[m for k in entries if (m:=re.fullmatch(r"pcmC([0-9]{1,4})D([0-9]{1,4})([cp])",k))]
    need(len(allpcm)==1 and int(allpcm[0][1])==n and allpcm[0][3]=="c","no unique capture-only PCM")
    device=int(allpcm[0][2]); ctl=f"controlC{n}"
    need(device<=1024 and ctl in entries,"exact mapped ALSA control/device not present")
    def node(k):
        source=p/k; sp=source.resolve(strict=True)
        need(sp==source and Path("/sys/class/sound",k).resolve(strict=True)==source,
             "ALSA class/direct ancestry disagreement")
        dev=attr(sp/"dev"); nodepath=Path("/dev/snd")/k; v=nodepath.lstat()
        need(stat.S_ISCHR(v.st_mode) and dev==f"{os.major(v.st_rdev)}:{os.minor(v.st_rdev)}"
             and os.major(v.st_rdev)==116,"ALSA node no longer matches exact sysfs char device")
        return dict(path=str(nodepath),sysPath=str(source),sysInode=sttuple(sp,stat.S_ISDIR),
                    nodeInode=(v.st_dev,v.st_ino),rdev=dev)
    pcm=node(allpcm[0][0]); control=node(ctl)
    return dict(card=n,device=device,subdevice=subdevice,pcm=pcm,control=control,interfaces=interfaces)

def no_legacy_aload(card, devroot=Path("/dev")):
    """Check only the mapped numeric-card fallback path, never follow/open it."""
    need(type(card) is int and 0<=card<=1024,"invalid numeric-card fallback selector")
    need(devroot.is_absolute() and devroot.resolve(strict=True)==devroot,"ambiguous /dev ancestry")
    p=devroot/f"aload{card}"
    def stamp():
        s=devroot.lstat()
        need(stat.S_ISDIR(s.st_mode) and os.access(devroot,os.X_OK,effective_ids=True),
             "unsearchable /dev; cannot distinguish missing legacy autoload path")
        return (s.st_dev,s.st_ino,s.st_mtime_ns,s.st_ctime_ns)
    before=stamp()
    for _ in range(2):
        try:
            p.lstat()
        except FileNotFoundError:
            pass
        else:
            raise ValueError(f"{p} exists (including aliases); numeric-card legacy fallback not excluded")
        need(stamp()==before and devroot.resolve(strict=True)==devroot,
             "changed /dev while verifying absent legacy autoload path")
    return dict(path=str(p),result="ENOENT",checkedBy="lstat-only",
                directoryDevice=before[0],directoryInode=before[1],view="this-worker")

def guard_driver(base,b):
    # Per-literal child check uses the exact stat IDs of both driver links
    # and their resolved target, supplied by passive mapping. No extra reads
    # from target. These checks are instantaneous and do not claim atomicity.
    need(base.endswith("}\n"),"wrong frozen original Tcl guard")
    extra=[]
    for n in ("0","1"):
        d=b[n]
        need(d["path"].endswith(f"/usb3/3-1/3-1:1.{n}"),"invalid exact audio interface path")
        ip=f"/sys/bus/usb/devices/3-1/3-1:1.{n}"
        vd,vi=d["inode"]; ld,li=d["driverLink"]; dd,di=d["driverTarget"]
        extra.extend((f"file stat {ip} ap",f"file lstat {ip}/driver al",f"file stat {ip}/driver ad",
            f'if {{$ap(dev) != {vd} || $ap(ino) != {vi} || $al(dev) != {ld} || $al(ino) != {li} || '
            f'$ad(dev) != {dd} || $ad(ino) != {di}}} {{error "T091 AC/AS driver drift"}}'))
    # Insert checks before emitting each successful scope marker.
    a,bmark=base.split('echo "T064_SCOPE ',1)
    return a+"\n".join(extra)+'\necho "T064_SCOPE '+bmark

class Scope:
    def __init__(self,snapshot,binding,child):
        self.snap=snapshot; self.binding=binding; self.child=child; self.idx=0; self.a=[]
    def identity(self):
        got=self.snap()
        if got!=self.binding:
            emit("passive-drift",observed=got)
            raise ValueError("p1d2/Zero/ALSA ownership drift")
        return got
    def anchor(self,phase):
        self.identity()
        a=self.child.anchor(phase)
        self.identity()
        if phase=="prepared-before-start":
            need(len(self.a)==1 and a["cookie"]==self.a[0]["cookie"] and
                 a["epoch"]==self.a[0]["epoch"]+1 and a["firstTicket"]==self.a[0]["oldTicket"]+1,
                 "prepared witness is not exactly one new same-boot epoch/ticket")
        if phase=="active-after-read":
            need(len(self.a)==2 and all(a[k]==self.a[1][k] for k in
                ("cookie","reset","mount","config","epoch","startOrd","firstArmOrd","firstTicket","stop","stopEpoch","nCancel")),
                "post-read stable boot/active/stop tuple changed")
            need(all(a[k]>=self.a[1][k] for k in ("ordinal","nArm","preloads","hwComplete","swConsumed")),
                 "post-read retained active progression regressed")
        self.a.append(a)
        return a

def worker(work,ad_sha,event_fd,ack_fd):
    g,d,plan,core,stock,parent=files()
    a,expect=approved(work,ad_sha,plan)
    def snap():
        y,z=(stock["identity_snapshot"](k) for k in ("3-1","3-2"))
        if dict(yd=y,zero=z)!=expect:
            emit("passive-drift",observed=dict(yd=y,zero=z))
            raise ValueError("different selected fresh boot/probe parent")
        return dict(yd=y,zero=z,**pcm_mapping(y,a["subdevice"]))
    one=snap(); need(one==snap(),"unstable initial same-parent ALSA mapping")
    emit("admission",admissionSHA256=ad_sha,details=a,binding=one)
    def now(): return time.monotonic_ns()//1000
    def check_legacy(phase):
        t=now()
        try:
            result=no_legacy_aload(one["card"])
        except (OSError,ValueError,TypeError,NotImplementedError) as e:
            emit("legacy-numeric-card-path",phase=phase,startUs=t,endUs=now(),card=one["card"],
                 path=f'/dev/aload{one["card"]}',result="stop",error=f"{type(e).__name__}: {e}")
            raise ValueError("legacy ALSA /dev/aloadN absence not established") from e
        emit("legacy-numeric-card-path",phase=phase,startUs=t,endUs=now(),card=one["card"],**result)
    check_legacy("before-idle-child")
    def open_admit(hw):
        need(hw==core["hardware_name"](one) and snap()==one,"mapped numeric-card binding drift before app open")
        check_legacy("immediately-before-snd_pcm_open")
    hard=[None]; post=[None]
    def ack():
        x=g["arm_child"](event_fd,ack_fd)
        hard[0]=x
        emit("pre-START-watchdog-ack",absoluteDeadlineUs=x)
        return x
    def log(kind,**kw):
        if kind=="pcm-single-read":
            post[0]=kw["endUs"]+plan["hostPlanningBounds"]["postUs"]
        emit(kind,**kw)
    decorated=dict(parent,scope_tcl=lambda x:guard_driver(parent["scope_tcl"](x),one["interfaces"]))
    def left():
        need(post[0] is not None and hard[0] is not None,"missing read/ARM before post child")
        return min(post[0],hard[0]-plan["hostPlanningBounds"]["finishUs"])
    rchild=g["StockChild"](plan,stock,decorated,expect,work,log,d["decode"],left)
    _,_,_,_,_,_,owner=g["preflight_for_later"](DEPS,log,ack,open_admit)
    measured=g["invoke_t087"](plan,core,one,owner,Scope(snap,one,rchild),log,
                             reserve=a["reserveFrames"],origin="native-exact-p1d2-single-attempt",now=now)
    # Failure may include observed ordinary close, which must be reviewed from
    # child output, not inferred from the outer exit code.
    return 0 if measured["passed"] else 2

def main(args):
    if args==["--audit"]:
        files()
        exact(DEPS/"T076-boot-native"/"boot-observed.json",OLD_BOOT)
        emit("audit",deviceAccess=False,trial=False,guardSHA256=GUARD,decoderSHA256=DECODER,
             legacyCardFallback="mandatory passive ENOENT on exact mapped /dev/aloadN before open")
        return 0
    need(len(args)>=3 and args[0] in ("--trial","--worker"),"file-only --audit or exact separately released --trial")
    mode,p,h,*rest=args
    w=Path(p)
    need(w.is_absolute() and w.resolve(strict=True)==w and w.stat().st_uid==os.getuid() and
         stat.S_IMODE(w.stat().st_mode)==0o700,"not the exclusive private admitted trial directory")
    if mode=="--worker":
        need(len(rest)==2 and os.getpid()==os.getpgrp() and os.getppid()>1,"not supervised worker")
        mark=json.loads((w/"attempt-spent.json").read_text())
        need(mark==dict(admissionSHA256=h,supervisor=os.getppid()),"worker/one-shot receipt not matched")
        fd,ack=map(int,rest)
        need(fd!=ack and all(x>2 and stat.S_ISFIFO(os.fstat(x).st_mode) for x in (fd,ack)),
             "no dedicated watchdog handshake pipes")
        return worker(w,h,fd,ack)
    need(not rest,"unexpected trial modifier")
    g,_,plan,*_=files()
    approved(w,h,plan)
    # Persist the spent marker before spawning the only worker; no reusing the
    # same approved private directory under any failure/timeout. A separately
    # released trial must pin this exact directory/admission and invocation.
    with (w/"attempt-spent.json").open("x") as f:
        json.dump(dict(admissionSHA256=h,supervisor=os.getpid()),f); f.flush(); os.fsync(f.fileno())
    doc=g["supervise"]([sys.executable,"-I","-B",str(Path(__file__).resolve()),"--worker",str(w),h],w,emit)
    return 0 if doc["exitCode"]==0 and doc["cutoff"] is None else 2

if __name__=="__main__":
    try: sys.exit(main(sys.argv[1:]))
    except (ValueError,OSError,TypeError,KeyError,AttributeError,subprocess.SubprocessError) as err:
        emit("stop",error=f"{type(err).__name__}: {err}",retry=False)
        sys.exit(2)
