#!/usr/bin/env python3
"""T115 exact held p1d2 two bounded SRAM samples; one no-examine MEM-AP attach."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
D=H/"T115-native"
MAP=((0x20002440,1),(0x200018f8,2),(0x20001608,3),(0x20001620,1),(0x20001654,2),
     (0x20001490,4),(0x20001530,5),(0x20001854,3),(0x20001d10,1))
ELF="b7aa538c24ba710db7b692c814048a6a1d6bbf2a1692a15ae26750d893e81aa4"
DES="952407a721ad7e023ae2f0bf92f84599d620e228cbb1cdd6532efaf33e2d6f3c"
OK_WARNING="Warn : Could not determine executable path, using configured BINDIR."

def need(x,e):
    if not x: raise ValueError(e)
def sha(b): return hashlib.sha256(b).hexdigest()
def pin(p,s):
    b=p.read_bytes()
    need(sha(b)==s,f"wrong fixed SHA256: {p}")
    return b
def unpack(f,s):
    ns=dict(__name__="t115_pinned",__file__=str(f))
    exec(compile(pin(f,s),str(f),"exec"),ns)
    return ns
def us(): return time.monotonic_ns()//1000
def emit(kind,**x): print(json.dumps(dict(kind=kind,us=us(),**x),separators=(",",":")),flush=True)
def save(p,x):
    with p.open("x") as f: json.dump(x,f,separators=(",",":")); f.write("\n")

def inputs():
    m=unpack(H/"t064-collect-t066-v2.py","33d56d2bf91a1e1c997ca2e4532556ea9206c37b04e0dc0f8cdb312575fa0438")
    n=unpack(H/"t064-t066-parent.py","8b6293f10546beaba3fa889aea9c75ec2332e0da214c9896cea3c874c3f11edc")
    b=json.loads(pin(H/"T113-boot-native"/"boot-observed.json",
                     "f73154bd18e3dd8093a60022de840a2cd472ca652f3edd1201d34382ed0d940f"))
    q=b["binding"]; y,z=q["yd"],q["zero"]
    need(b["candidate"]["elfSHA256"]==ELF and sha(bytes.fromhex(y["descriptorHex"]))==b["candidate"]["descriptorSHA256"]==DES
         and (y["sysDev"],y["sysInode"],y["usbfsDev"],y["usbfsInode"],y["rdev"])==(158,1651734,7,3055,"189:331")
         and (y["fields"]["busnum"],y["fields"]["devnum"],y["fields"]["bConfigurationValue"],y["fields"]["serial"])==
             ("3","76","1","5044187858B16B0C")
         and (z["sysDev"],z["sysInode"],z["usbfsDev"],z["usbfsInode"],z["rdev"])==(158,458308,7,2425,"189:297")
         and z["fields"]["serial"]=="5044466888A8CC1C",
         "original held anchor failed")
    previous=json.loads(pin(H/"T113-samples-native"/"pre-open.json",
                            "d5de13eb77063471b8b8ca620bd1257d8e2c5da08e9a8fc2f088116ebfd17e96"))["binding"]
    need(all(previous[k]==q[k] for k in ("yd","zero")),"original capture binding does not match boot")
    a=H.parent/"builder/T088-f908893a"
    active=json.loads(pin(a/"active-layout.json","9feba2c9422242bab2a66205bb13489669b26d006000da44c52076a3a7a7fc5b"))
    wd=json.loads(pin(a/"withdrawal-layout.json","9b16913d17c452cab0a42df424fe1ac5b77e9b661c52d2234b1522264f81419e"))
    need(active["elf_sha256"]==wd["elf_sha256"]==ELF and active["boot_cookie"]["address"]=="0x200018f8"
         and wd["owner_slot"]["address"]=="0x20002440" and wd["owner_slot"]["expected_active_value"]=="0x20001478"
         and active["class_current"]["alt_setting_1[0]"]["address"]=="0x20001d10",
         "wrong scoped map identity")
    need(sum(c for _,c in MAP)==22,"wrong per-set word budget")
    return m,n,q,active,wd

def program(m,n,q):
    base=n["scope_tcl"](q)
    base=base.replace('echo "T064_SCOPE ', 'echo "T115_SCOPE ',1)
    inject=[
      'set root /sys/bus/usb/devices',
      'foreach {port name} {3-1 yd-descriptors.bin 3-2 zero-descriptors.bin} {',
      '  set f [open "$root/$port/descriptors" rb]; set a [read $f]; close $f',
      '  set f [open $name rb]; set b [read $f]; close $f',
      '  if {$a ne $b} {error "T115 selected USB descriptor bytes drifted"}',
      '}',
    ]
    text=base.split('echo "T115_SCOPE ',1)
    need(len(text)==2,"wrong shared guard shape")
    base=text[0]+"\n".join(inject)+'\necho "T115_SCOPE '+text[1]
    t=[m["TARGET_TCL"],base,"t064_scope before-init",
       'echo "T115_INIT_BEGIN core_state_not_observed wall_us=[clock microseconds]"',
       "init","t064_scope after-init"]
    for i in (1,2):
        for j,(a,c) in enumerate(MAP):
            tag=f"{i}-{j}"
            v=f"p{i}_{j}"
            t.extend([f"t064_scope {tag}",
                      f"set {v} [rp2040.sram read_memory 0x{a:08x} 32 {c}]",
                      f'echo "T115_WORDS {i} 0x{a:08x} {c} wall_us=[clock microseconds] ${v}"',
                      f'if {{[llength ${v}] != {c}}} {{error "T115 short read at {a:#x}"}}'])
            if j==0:
                t.append(f'if {{[lindex ${v} 0] != 0x20001478}} {{error "T115 owner mismatch; stop"}}')
            if j==1:
                t.append(f'if {{[lindex ${v} 0] == 0 && [lindex ${v} 1] == 0}} {{error "T115 zero cookie; stop"}}')
            if i==2:
                t.append(f'if {{${v} ne $p1_{j}}} {{error "T115 second set drift at {a:#x}; stop"}}')
        if i==1: t.append("sleep 30")
    t.extend(["t064_scope before-shutdown",'echo "T115_BOUNDED_MATCH sets=2 words_each=22 bytes_total=176"',"shutdown",""])
    return "\n".join(t)

def decode(raw,active,wd):
    s=raw.decode("utf8","strict")
    for x in ("Open On-Chip Debugger 0.12.0","TARGET_NAMES=rp2040.sram","TARGET_TYPE=mem_ap","DAP_NAMES=rp2040.dap0",
              "T115_BOUNDED_MATCH sets=2 words_each=22 bytes_total=176","shutdown command invoked"):
        need(s.splitlines().count(x)==1,f"missing or repeated exact checkpoint {x}")
    need(s.count("serial=5044466888A8CC1C")==1 and "clock speed 1000 kHz" in s,"wrong actual SWD adapter or speed")
    for line in s.splitlines():
        if re.search(r"^Warn|^Error|Cortex-M|lockup|halted|failed|unable",line,re.I):
            need(line==OK_WARNING,f"native diagnostic: {line}")
    out=[]
    ops=[]
    for line in s.splitlines():
        if line.startswith("T115_SCOPE "): ops.append(line.split()[1])
        if not line.startswith("T115_WORDS "): continue
        _,i,a,n,w,*vs=line.split()
        i,a,n,when=int(i),int(a,0),int(n),int(w.split("=",1)[1])
        v=[int(x,0) for x in vs]
        need(len(v)==n and all(0<=j<=0xffffffff for j in v),"raw word count/range mismatch")
        out.append((i,a,n,when,v))
    need(ops==["before-init","after-init"]+[f"{i}-{j}" for i in (1,2) for j in range(len(MAP))]+["before-shutdown"],
         "wrong per-range scope or init sequence")
    need([(i,a,n) for i,a,n,_,_ in out]==[(i,a,n) for i in (1,2) for a,n in MAP],"did not receive exact two scoped sets")
    need(all(x[3]<=y[3] for x,y in zip(out,out[1:])),"nonmonotone raw wall-clock labels")
    g=[x[-1] for x in out[:len(MAP)]]
    need(g==[x[-1] for x in out[len(MAP):]],"raw sets differ")
    owner,cookie,gwd,ver,old,cur,first,live,classalt=g
    need(owner==[0x20001478] and any(cookie),"incorrect owner or zero boot marker")
    phase,fault,attempts=gwd
    alt,epoch,pfault,stop=cur
    refuse,so,fo,ft,fe=first
    eold,told=old[1],old[0]
    ca=classalt[0]&255
    en=wd["enums"]
    bystage={v:k for k,v in en["wd_stage"].items()}
    byfault={v:k for k,v in en["wd_fault"].items()}
    fbits=active["p1_fault_bits"]
    need(phase in bystage and fault in byfault and 0<=alt<=1 and 0<=ca<=1 and 0<=epoch<=15 and
         0<=fe<=15 and 0<=eold<=15 and 0<=stop<=5 and not(pfault&~sum(fbits.values())),
         "mapped value outside exact enum/range; inconclusive")
    block=(phase==5 and fault>0) or bool(pfault) or stop==4
    next_p0=told>0 and eold>0 and eold<fe==epoch and ft>told and 0<so<fo
    return dict(rawWords=sum(len(g) for g in g)*2,staticPair=True,owner=hex(owner[0]),
                currentCookie=f"{cookie[1]:08x}{cookie[0]:08x}",observedEarlierCookie=False,
                pdw=dict(phase=bystage[phase],fault=byfault[fault],attempts=attempts,verified=ver[0],
                         oldTicket=told,oldEpoch=eold),
                p1=dict(alt=alt,actualASAlt=ca,epoch=epoch,fault=hex(pfault),
                        faultNames=[k for k,v in fbits.items() if pfault&v],stop=stop,refuse=refuse,startOrd=so,
                        firstArmOrd=fo,firstTicket=ft,firstEpoch=fe,
                        liveTicket=live[0],liveEpoch=live[1],livePacket=live[2]),
                stickyTargetBlock=bool(block),actualLaterPublicationPastOldP0=bool(next_p0),
                classification="retained target-side block" if block else
                               "ordered newer first p0 publication" if next_p0 else "inconclusive",
                attributionToArecord=False,errnoObserved=False,ackObserved=False,samplesObserved=False)

def main(args):
    m,n,q,a,w=inputs()
    t=program(m,n,q)
    if args==["--audit-only"]:
        emit("file-only",scope="two exact SRAM sets, no attach",configSHA256=sha(t.encode()),bytes=176)
        return
    need(args==["--read-once"],"only released T115 read-only session")
    D.mkdir(mode=0o700)
    for p,s in m["STOCK"].items(): pin(Path(p),s)
    f=D/"memap.cfg"; f.write_bytes(t.encode())
    for k in ("yd","zero"):
        (D/(k+"-descriptors.bin")).write_bytes(bytes.fromhex(q[k]["descriptorHex"]))
    def passive(label):
        begin=us()
        one=dict(zip(("yd","zero"),(m["identity_snapshot"](k) for k in ("3-1","3-2"))))
        two=dict(zip(("yd","zero"),(m["identity_snapshot"](k) for k in ("3-1","3-2"))))
        save(D/f"inventory-{label}.json",dict(startUs=begin,endUs=us(),first=one,second=two,expected=one==two==q))
        need(one==two==q,"exact held p1d2/Zero instance drift")
    passive("before")
    argv=["/usr/bin/openocd","-f",str(f)]
    raw=D/"memap-read.log"
    begin=us()
    emit("one-mem-ap-session",argv=argv,configSHA256=sha(f.read_bytes()),runnerSHA256=sha(Path(__file__).read_bytes()),
         bytesMax=176,startUs=begin,coreStateObserved=False)
    rc=None; timed=False
    try:
        try:
            with raw.open("xb") as o:
                rc=subprocess.run(argv,cwd=D,stdout=o,stderr=subprocess.STDOUT,timeout=3,check=False).returncode
        except subprocess.TimeoutExpired:
            timed=True
    finally:
        emit("mem-ap-return",rc=rc,timeout=timed,endUs=us(),rawSHA256=sha(raw.read_bytes()) if raw.exists() else None)
        passive("after")
    need(rc==0 and not timed,"one MEM-AP process did not complete; retain originals, no retry")
    decoded=decode(raw.read_bytes(),a,w)
    save(D/"decoded.json",decoded)
    emit("t115-held-target-state",**decoded)

if __name__=="__main__":
    try: main(sys.argv[1:])
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        print(json.dumps(dict(kind="stop",error=f"{type(e).__name__}: {e}",retry=False)),flush=True)
        sys.exit(1)
