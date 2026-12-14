#!/usr/bin/env python3
"""T078: one exact same-handle device-recipient IN pair after independently reviewed T076."""
import argparse, ctypes as C, hashlib, json, os, re, runpy, secrets, struct, sys, time
from pathlib import Path
H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
A=H.parent/"architect"
BOOT=H/"T076-boot-native"
LOAD=H/"T076-load-native"
PINS={
    BOOT/"boot-observed.json":"0f33096ec355004eb26a6c0c4ebe7a35cab377a5928d69847acb0f769d551f47",
    BOOT/"bench-shell-primary.json":"968d5a2a7a54aa343e58091f2fd8ab81ada0576e553ca986fe221bfed9ec70b8",
    BOOT/"audio-binding-first.json":"e6027c41d2f8cee378f0ca60d58165fc2f7b8c670ef0bd4b21bdd83bd10fe222",
    BOOT/"audio-binding-final.json":"e6027c41d2f8cee378f0ca60d58165fc2f7b8c670ef0bd4b21bdd83bd10fe222",
    LOAD/"bench-shell-primary.json":"a4d36af203892194c3744cf09e856e674563b4eac17cef46141c3a1fb1e908dc",
    H/"t052-read.py":"38629691d3045dc360dba76baa4aa9d3e11b694d150f0e12918ab5a17f0c5525",
    H/"t064-collect-t066-v2.py":"33d56d2bf91a1e1c997ca2e4532556ea9206c37b04e0dc0f8cdb312575fa0438",
    A/"T034-pcm1.json":"75910e4d4e3feb6c3a4b025b331f8309f3883800f9cc8da69c2969fd1cea6f95",
    A/"T069-p1g1.json":"1f8489161ad0ed8d1fafff4e262de538a8ab05008c4b1278f04d5c1aee8be39b",
    A/"T069-release.json":"345a3e48387c8918b0e913e00290c7017045e0e380901280428368913ceca245"
}
DESC="a703d5f8114e1409ce6e74e5fcf0f1ab8087942402bdc19f8bbc6b477f74019c"
UID="5044187858B16B0C"
ADDR=72
TIMEOUT_MS=1000
LABELS=("P1S1","G1S1") # passive diagnostic, not T071's G0/G1 transcript
def sha(x): return hashlib.sha256(x).hexdigest()
def us(): return time.monotonic_ns()//1000
def emit(kind,**x): print(json.dumps(dict(kind=kind,us=us(),**x),separators=(",",":")),flush=True)
def need(x,e):
    if not x: raise ValueError(e)
def pin(p,s):
    b=Path(p).read_bytes()
    need(sha(b)==s,f"wrong file digest: {p}")
    return b
def read_inputs():
    b={p:pin(p,h) for p,h in PINS.items()}
    for p in (LOAD,BOOT):
        v=json.loads(b[p/"bench-shell-primary.json"])
        need(type(v["exit_code"]) is int and v["exit_code"]==0 and v["timed_out"] is False
             and v["truncated"] is False,"not exact clean original T076")
    q=json.loads(b[BOOT/"boot-observed.json"])
    own=json.loads(b[BOOT/"audio-binding-final.json"])
    p1=json.loads(b[A/"T034-pcm1.json"])
    g=json.loads(b[A/"T069-p1g1.json"])
    d=bytes.fromhex(g["deviceHex"])+b"".join(bytes.fromhex(r[1]) for r in g["configBlocks"])
    y,z=(q["binding"][k] for k in ("yd","zero"))
    need(len(d)==145 and sha(d)==q["candidate"]["descriptorSHA256"]==DESC and y["descriptorHex"]==d.hex() and
         y["fields"]["devnum"]=="72" and (y["sysDev"],y["sysInode"],y["usbfsDev"],y["usbfsInode"],y["rdev"])==
             (158,1477995,7,3005,"189:327") and y["fields"]["serial"]==UID and
         z["fields"]["devnum"]=="42" and (z["sysDev"],z["sysInode"],z["usbfsDev"],z["usbfsInode"],z["rdev"])==
             (158,458308,7,2425,"189:297"),"wrong exact T076 projection")
    need(own["yd"]==y and own["zero"]==z and set(own["interfaces"])=={"0","1"} and
         all(i["driver"]["path"]=="/sys/bus/usb/drivers/snd-usb-audio" for i in own["interfaces"].values()),
         "wrong T076 exact two driver links")
    return q,own["interfaces"],d,(p1["snapLE32"],g["receiptLE32"])
def iface(known):
    actual={}
    for i,w in known.items():
        p=Path(w["path"]).resolve(strict=True)
        d=p/"driver"
        s=d.resolve(strict=True)
        f=p/"interface"
        try: text=f.read_bytes().hex()
        except FileNotFoundError: text=None
        actual[i]=dict(path=str(p),fields={k:(p/k).read_text().rstrip("\n") for k in w["fields"]},
            driver=dict(state="bound",link=str(d.readlink()),path=str(s),name=s.name),
            cachedStringHex=text,interfaceInode=p.stat().st_ino)
    return actual
def specs(j,k):
    need(0<j<=65535 and 0<k<=65535 and j!=k,"invalid distinct fresh tags")
    return ((LABELS[0],j,struct.pack("<BBHHH",0xc0,0x50,j,1,256),256),
            (LABELS[1],k,struct.pack("<BBHHH",0xc0,0x51,k,0x0201,128),128))
def decode(b,k,j,fields):
    n=len(fields)
    need(len(b)==n*4 and b[:4]==k.encode("ascii") and struct.unpack_from("<I",b,4)[0]==j,
         f"wrong exact {k} length/magic/tag")
    return dict(zip(fields,struct.unpack(f"<{n}I",b)))
def state(p,g):
    armkeys=("nArm","nHwComplete","nSwConsumed","nProvenCancel","nQueuedRefs","preloadCount")
    livekeys=tuple(k for k in p if k.startswith("live_"))
    orders=tuple(k for k in p if k.endswith("Ord") and k!="eventOrdinal")
    stopkeys=("lastStopEpoch","lastStopDisposition","stopHwOwnedMask","stopRefsAtEntry","fenceOwnedMask",
              "fenceBufStatus","fenceOldRefs","terminalTicket","terminalIrqTicket","terminalConsumedTicket",
              "cancelAckTicket","lastIrqTicket","lastConsumedTicket","firstTicket","firstEpoch")
    keys=armkeys+livekeys+orders+stopkeys+("lateOldEvents","nAmbiguous","faultBits","lastEpoch","asAlt")
    pzero=all(p[k]==0 for k in keys)
    gkeys=("gateState","firstFailure","runK","grantSetupSeq","terminalTicket","consumeSetupSeq","grantOrd","consumeOrd",
           "setupUsLo","setupUsHi","terminalUsLo","terminalUsHi","consumeUsLo","consumeUsHi","p1ArmsAtTerminal",
           "p1ArmsAtConsume","p1StartOrd","p1FirstTicket","matchedFlags","unsafeHistory")
    gzero=all(g[k]==0 for k in gkeys)
    bridge=(p["effectiveConfig"]==g["effectiveConfig"]==1 and p["busResetSeq"]==g["p1BusResetSeq"]>0 and
            p["mountSeq"]==g["p1MountSeq"]>0 and g["observerResetEpoch"]>0 and g["currentSetupSeq"]>0 and
            ((p["uptimeUsHi"]<<32)|p["uptimeUsLo"])<=((g["nowUsHi"]<<32)|g["nowUsLo"]) and
            bool(g["cookieLo"] or g["cookieHi"]))
    return dict(lockedE0NoArmsFaultsOrRefs=pzero and gzero and bridge,contextBridge=bridge,
                actualP1={k:p[k] for k in keys},actualGate={k:g[k] for k in gkeys},preGrantDenied=g["preGrantDenied"])
def acquire(q,interfaces,d,fields,review):
    api=runpy.run_path(str(H/"t052-read.py"))
    snap=runpy.run_path(str(H/"t064-collect-t066-v2.py"))["identity_snapshot"]
    P,U8,Desc=(api[k] for k in ("P","U8","Desc"))
    l=api["libusb"]()
    vv=l.libusb_get_version().contents
    version=(vv.maj,vv.minor,vv.micro,vv.nano)
    need(version==(1,0,26,11724),"not proven exact runtime")
    j=1+secrets.randbelow(65535)
    k=1+secrets.randbelow(65534)
    if k>=j: k+=1
    plan=specs(j,k)
    emit("plan",bootSHA256=PINS[BOOT/"boot-observed.json"],independentBootReview=review,
         artifact=q["candidate"],setupOrder=[dict(label=k,tag=j,setupHex=s.hex(),timeoutMs=TIMEOUT_MS,requestBytes=n)
                      for k,j,s,n in plan],libusb=version,driverLinksOnly=True,
         budget="one handle, P1S1 IN then G1S1 IN, no claim or OUT",sourceSHA256=sha(Path(__file__).read_bytes()))
    def key(dev):
        ports=(U8*8)()
        n=l.libusb_get_port_numbers(dev,ports,len(ports))
        return l.libusb_get_bus_number(dev),l.libusb_get_device_address(dev),list(ports[:n]) if n>=0 else None
    h=P(); ctx=P(); dl=C.POINTER(P)(); started=False
    def guard(phase):
        t=us()
        binding={k:snap(path) for k,path in (("yd","3-1"),("zero","3-2"))}
        observed=iface(interfaces)
        cached=None
        if h:
            dev=l.libusb_get_device(h)
            desc=Desc()
            rc=l.libusb_get_device_descriptor(dev,C.byref(desc))
            cached=dict(identity=key(dev),descRc=rc,deviceHex=desc.wire().hex(),speed=l.libusb_get_device_speed(dev))
        emit("binding",phase=phase,handleId=1 if h else None,startUs=t,endUs=us(),binding=binding,
             interfaces=observed,cachedHandle=cached)
        need(binding==q["binding"] and observed==interfaces and binding=={k:snap(path) for k,path in
             (("yd","3-1"),("zero","3-2"))},"changed exact current p1g1/Zero/driver projection")
        if cached is not None:
            need(cached==dict(identity=(3,ADDR,[1]),descRc=0,deviceHex=d[:18].hex(),speed=2),
                 "cached same-handle identity differs")
    r=dict(attempted=0,completed=0,errors=[],verdict=None)
    try:
        guard("before-init")
        rc=l.libusb_init(C.byref(ctx)); started=rc==0
        need(started,f"libusb_init rc={rc}")
        n=l.libusb_get_device_list(ctx,C.byref(dl))
        need(n>=0,f"libusb_get_device_list rc={n}")
        choices=[v for v in dl[:n] if key(v)==(3,ADDR,[1])]
        need(len(choices)==1,"not exactly one target libusb device")
        guard("immediately-before-open")
        t=us()
        rc=l.libusb_open(choices[0],C.byref(h))
        emit("handle-open",handleId=1,rc=rc,startUs=t,endUs=us())
        need(rc==0 and h,f"exact libusb open rc={rc}")
        values=[]
        for (label,tag,s,n),f in zip(plan,fields):
            guard("before-"+label)
            buf=(U8*n)()
            t=us(); r["attempted"]+=1
            rc=l.libusb_control_transfer(h,0xc0,s[1],tag,int.from_bytes(s[4:6],"little"),buf,n,TIMEOUT_MS)
            end=us()
            body=bytes(buf[:min(rc,n)]) if rc>=0 else b""
            emit("control",handleId=1,label=label,tag=tag,setupHex=s.hex(),startUs=t,endUs=end,
                 timeoutMs=TIMEOUT_MS,requestedLength=n,actualLength=rc if rc>=0 else None,rc=rc,
                 dataHex=body.hex(),error=None if rc>=0 else l.libusb_error_name(rc).decode())
            need(rc==n,f"{label}: short/failed read rc={rc}")
            doc=decode(body,label,tag,f)
            emit("decoded",label=label,fields=doc)
            values.append(doc); r["completed"]+=1
        r["verdict"]=state(*values)
    except (OSError,ValueError,TypeError,KeyError) as e:
        r["errors"].append(f"{type(e).__name__}: {e}")
    finally:
        if h:
            try: guard("final-before-close")
            except (OSError,ValueError,TypeError,KeyError) as e: r["errors"].append(f"before-close: {e}")
            t=us(); l.libusb_close(h); h=P()
            emit("handle-close",handleId=1,startUs=t,endUs=us(),api="void libusb_close")
            try: guard("final-after-close")
            except (OSError,ValueError,TypeError,KeyError) as e: r["errors"].append(f"after-close: {e}")
        if dl: l.libusb_free_device_list(dl,1)
        if started: l.libusb_exit(ctx)
    emit("receipt",**r)
    return bool(r["errors"])
def main():
    p=argparse.ArgumentParser()
    p.add_argument("mode",choices=("audit-files","one-pair-after-independent-review"))
    p.add_argument("--review")
    p.add_argument("--review-sha256")
    a=p.parse_args()
    q,own,d,fields=read_inputs()
    if a.mode=="audit-files":
        a,b=specs(0x1234,0x5678)
        need(a[2].hex()=="c050341201000001" and b[2].hex()=="c051785601028000" and
             [len(x) for x in fields]==[64,32],"wrong exact oracle or literal API setup")
        emit("file-only",candidate=q["candidate"],priorDrivers={i:w["driver"] for i,w in own.items()})
        return 0
    need(a.review and a.review_sha256,"no separate independent exact T076 boot review")
    pin(a.review,a.review_sha256)
    return int(acquire(q,own,d,fields,dict(path=a.review,sha256=a.review_sha256)))
if __name__=="__main__":
    try: sys.exit(main())
    except (OSError,ValueError,TypeError,KeyError) as e:
        emit("stop",error=f"{type(e).__name__}: {e}")
        sys.exit(2)
