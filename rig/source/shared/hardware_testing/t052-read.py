#!/usr/bin/env python3
"""T052 exact device-recipient PCM diagnostic: zero interface claims; one EP0 request."""
import ctypes as c
import hashlib
import json
import os
from pathlib import Path
import secrets
import stat
import struct
import sys
import time

US = Path("/sys/bus/usb/devices")
T051 = "e0f3d2be4fa6b7141c1d3bb1d5d7eefbedbe68caea79c364623f23ff22f4629a"
IDENTITY = "28824d4a5b19b79d884006ec0efd87f431abdb48b77ae12f65301b4d218c5976"
T034 = "e908a0de85089ecb7feee028d49c72f205284f59568f5c9b5aecc8b9d65714b3"
ORACLE = "75910e4d4e3feb6c3a4b025b331f8309f3883800f9cc8da69c2969fd1cea6f95"
DESC = "3d190429ba80140113571705cbefa84691877225e678bf4fe0b6aad877975189"
ZERO = "f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a"


def us():
    return time.monotonic_ns() // 1000


def emit(kind, **row):
    print(json.dumps(dict(kind=kind, us=us(), **row), separators=(",",":")), flush=True)


def need(ok, why):
    if not ok:
        raise ValueError(why)


def sha(b):
    return hashlib.sha256(b).hexdigest()


def pin(path, digest):
    b = Path(path).read_bytes()
    need(sha(b) == digest, f"exact hash mismatch {path}")
    return b


def load_inputs(h, a):
    p = h / "T051-capture-native"
    identity = json.loads(pin(p/"p1v1-identity.json", IDENTITY))
    rows = [json.loads(x) for x in pin(p/"capture.jsonl", T051).splitlines()]
    rel = json.loads(pin(a/"T034-release.json", T034))
    need(rel["release"]=="O001-T034-P1-v1" and rel["sha256"]["T034-pcm1.json"]==ORACLE, "T034 pin disagreement")
    spec = json.loads(pin(a/"T034-pcm1.json", ORACLE))
    d = bytes.fromhex(spec["deviceHex"])
    cfg = b"".join(bytes.fromhex(x) for _,x in spec["configBlocks"])
    need((len(d),len(cfg))==(18,127) and sha(d+cfg)==DESC, "T034 descriptor mismatch")
    strings = {"0":"04030904"}
    for i in range(1,6):
        b=spec["strings"][str(i)].encode("utf-16le")
        strings[str(i)]=(bytes((len(b)+2,3))+b).hex()
    controls = [x for x in rows if x["kind"]=="control"]
    need(len(controls)==8 and [x["dataHex"] for x in controls]==[d.hex(),cfg.hex(),*strings.values()] and
         all(x["rc"]==x["actualLength"]==len(bytes.fromhex(x["dataHex"])) for x in controls), "prior exact live raw strings absent")
    final = {x["port"]:x for x in rows if x["kind"]=="passive-identity" and x["phase"]=="after-sequence-before-cleanup"}
    need(set(final)=={"3-1","3-2"} and all(x["complete"] for x in final.values()), "missing T051 final exact passive binding")
    owners = {(x["interface"],x["rc"]) for x in rows if x["kind"]=="owner" and x["operation"]=="kernel-driver-initial"}
    need(owners=={(0,1),(1,1)} and not any(x["kind"].startswith("iso-") for x in rows), "prior attempt not driver-only")
    plan=next(x for x in rows if x["kind"]=="plan")
    return identity,final,strings,d,cfg,spec,set(plan["tags"])


def snapshot(prior, identity, raw_descriptors, strings):
    start=us()
    seen={}
    for port in ("3-1","3-2"):
        r=prior[port]
        parent=(US/port).resolve(strict=True)
        s=parent.stat()
        node=Path(r["node"])
        n=node.lstat()
        attrs={k:(parent/k).read_text().rstrip("\n").encode().hex() for k in r["attrsHex"]}
        actual={"path":str(parent),"rootDev":s.st_dev,"rootInode":s.st_ino,"node":str(node),
                "nodeDev":n.st_dev,"nodeInode":n.st_ino,"rdevMajor":os.major(n.st_rdev),"rdevMinor":os.minor(n.st_rdev),
                "attrsHex":attrs}
        want={k:r[k] for k in actual if k!="path"}
        want["path"]=bytes.fromhex(r["sysfsPathHex"]).decode()
        need(stat.S_ISCHR(n.st_mode) and actual==want, f"{port}: T051 parent/node/projection changed")
        raw=(parent/"descriptors").read_bytes()
        need((raw==raw_descriptors if port=="3-1" else sha(raw)==ZERO), f"{port}: exact descriptor changed")
        actual["descriptorHex"]=raw.hex()
        actual["descriptorSHA256"]=sha(raw)
        if port=="3-1":
            actual["manufacturer"]= (parent/"manufacturer").read_text().rstrip("\n")
            need(actual["manufacturer"]=="MiniMIDI", "manufacturer changed")
            actual["interfaces"]={}
            for i,sub in ((0,"01"),(1,"02")):
                q=(parent/f"3-1:1.{i}").resolve(strict=True)
                need(q.parent==parent and (q/"bInterfaceClass").read_text().strip()=="01" and
                     (q/"bInterfaceSubClass").read_text().strip()==sub and
                     (q/"bInterfaceNumber").read_text().strip()==f"{i:02x}", "wrong exact audio interfaces")
                driver=(q/"driver").resolve(strict=True)
                need(str(driver)==identity["interfaces"][str(i)]["driver"]=="/sys/bus/usb/drivers/snd-usb-audio", f"audio driver changed IF{i}")
                f=q/"interface"; cached=f.read_bytes().hex() if f.is_file() else None
                need(cached==identity["interfaces"][str(i)]["cachedStringHex"], f"audio string projection changed IF{i}")
                actual["interfaces"][str(i)]=dict(path=str(q),driver=str(driver),cachedStringHex=cached)
            # Exact actual wire strings came from T051 on this still pinned
            # parent instance. Do not fetch them again, or invent an IAD sysfs string.
            actual["retainedT051WireStringsHex"]=strings
        need(parent.stat().st_ino==s.st_ino and node.lstat().st_ino==n.st_ino, f"{port} changed during metadata reads")
        seen[port]=actual
    return dict(startUs=start,endUs=us(),ports=seen)


P=c.c_void_p
U8=c.c_uint8
U16=c.c_uint16
INT=c.c_int


class Desc(c.Structure):
    _fields_=[("length",U8),("type",U8),("usb",U16),("cls",U8),("sub",U8),("proto",U8),
              ("ep0",U8),("vid",U16),("pid",U16),("bcd",U16),("man",U8),("prod",U8),("ser",U8),("configs",U8)]
    def wire(self):
        return struct.pack("<BBHBBBBHHHBBBB",*(getattr(self,k) for k,_ in self._fields_))


class Version(c.Structure):
    _fields_=[(x,U16) for x in ("maj","minor","micro","nano")]


def libusb():
    l=c.CDLL("libusb-1.0.so.0")
    for name,args,ret in (
        ("get_version",[],c.POINTER(Version)),("init",[c.POINTER(P)],INT),("exit",[P],None),
        ("get_device_list",[P,c.POINTER(c.POINTER(P))],c.c_ssize_t),("free_device_list",[c.POINTER(P),INT],None),
        ("get_bus_number",[P],U8),("get_device_address",[P],U8),("get_port_numbers",[P,c.POINTER(U8),INT],INT),
        ("get_device_speed",[P],INT),("get_device_descriptor",[P,c.POINTER(Desc)],INT),("get_device",[P],P),
        ("open",[P,c.POINTER(P)],INT),("close",[P],None),("kernel_driver_active",[P,INT],INT),
        ("control_transfer",[P,U8,U8,U16,U16,c.POINTER(U8),U16,c.c_uint],INT),
        ("error_name",[INT],c.c_char_p),
    ):
        f=getattr(l,"libusb_"+name)
        f.argtypes=args; f.restype=ret
    return l


def decode(raw,tag,spec):
    need(len(raw)==256 and raw[:4]==b"P1S1","incomplete or wrong snapshot format")
    names=spec["snapLE32"]
    need(len(names)==64,"wrong T034 snapshot map")
    w=dict(zip(names,struct.unpack("<64I",raw)))
    need(w["challenge16"]==tag and w["effectiveConfig"]==1 and w["reserved0"]==w["reserved1"]==0 and
         (w["uptimeUsLo"] or w["uptimeUsHi"]),"snapshot context, tag, or reserved field mismatch")
    return w


def acquire(l,d,desc_guard,tag,record):
    def check(rc,name):
        if rc<0:
            raise OSError(f"{name}: {l.libusb_error_name(rc).decode()} ({rc})")
        return rc
    def device_key(chosen):
        ports=(U8*8)()
        n=l.libusb_get_port_numbers(chosen,ports,len(ports))
        return (l.libusb_get_bus_number(chosen),l.libusb_get_device_address(chosen),list(ports[:n]) if n>=0 else None)
    ctx=P()
    check(l.libusb_init(c.byref(ctx)),"libusb_init")
    devlist=c.POINTER(P)()
    try:
        n=check(l.libusb_get_device_list(ctx,c.byref(devlist)),"libusb_get_device_list")
        found=[devlist[i] for i in range(n) if device_key(devlist[i])==(3,65,[1])]
        need(len(found)==1, "expected exactly one libusb 3-1/003:065")
        chosen=found[0]; h=P()
        desc_guard("before-open")
        begin=us()
        rc=l.libusb_open(chosen,c.byref(h))
        emit("handle-open",startUs=begin,endUs=us(),rc=rc,handleId=1)
        check(rc,"libusb_open_exact_usbfs_parent")
        try:
            actual=l.libusb_get_device(h)
            need(actual==chosen and device_key(actual)==(3,65,[1]) and l.libusb_get_device_speed(actual)==2,
                 "handle device instance/path/speed mismatch")
            cached=Desc()
            check(l.libusb_get_device_descriptor(actual,c.byref(cached)),"libusb_get_device_descriptor (cached)")
            emit("cached-handle-identity",handleId=1,bus=3,address=65,physicalPorts=[1],speed="FS",deviceHex=cached.wire().hex(),
                 source="libusb cached device descriptor; retained strings are pinned separately to unchanged T051 parent")
            need(cached.wire()==d, "same-handle cached device descriptor differs")
            for iface in (0,1):
                k=l.libusb_kernel_driver_active(h,iface)
                emit("driver",handleId=1,interface=iface,rc=k)
                need(k==1, f"kernel ownership changed or unreadable IF{iface} rc={k}")
            desc_guard("same-handle-immediately-before-one-control-IN")
            buf=(U8*256)()
            setup=struct.pack("<BBHHH",0xc0,0x50,tag,1,256)
            begin=us(); record["requestAttempted"]=True
            # The only transfer API call in the tool. Device recipient, vendor IN.
            rc=l.libusb_control_transfer(h,0xc0,0x50,tag,1,buf,256,2000)
            end=us(); got=bytes(buf[:min(rc,256)]) if rc>=0 else b""
            record["replyHex"]=got.hex()
            emit("control",handleId=1,startUs=begin,endUs=end,timeoutMs=2000,setupHex=setup.hex(),rc=rc,
                 actualLength=max(0,rc),dataHex=got.hex(),error=None if rc>=0 else l.libusb_error_name(rc).decode())
            check(rc,"device-recipient PCM1 snapshot")
            need(rc==256,"short/oversize single PCM snapshot")
            return got
        finally:
            t=us(); l.libusb_close(h); emit("handle-close",handleId=1,startUs=t,endUs=us(),api="void libusb_close")
    finally:
        if devlist:
            l.libusb_free_device_list(devlist,1)
        l.libusb_exit(ctx)


def main():
    mode,h,a=sys.argv[1:]
    identity,prior,strings,d,cfg,spec,used=load_inputs(Path(h),Path(a))
    if mode=="--audit-only":
        # No libusb library load and no sysfs paths touched in this check.
        need(Desc(*struct.unpack("<BBHBBBBHHHBBBB",d)).wire()==d,"backend ABI cached descriptor encoding")
        print("Exact offline T051 eight control matches, T034 and passive guards; no device access")
        return 0
    need(mode=="--one-read-authorized","separate live scope required")
    while (tag:=secrets.randbelow(65535)+1) in used:
        pass
    emit("plan",coldBootAssumed=False,parent="3-1",bus=3,address=65,setupHex=struct.pack("<BBHHH",0xc0,0x50,tag,1,256).hex(),
         tag=f"{tag:04X}",timeoutMs=2000,sourceSHA256=sha(Path(__file__).read_bytes()),t051CaptureSHA256=T051,
         linkedDescriptorSHA256=DESC,t034ReleaseSHA256=T034,t034OracleSHA256=ORACLE,
         wireBudget="one EP0 vendor device IN; no interface claim or independent wire string reread")
    r=dict(requestAttempted=False,replyHex="",errors=[],decoded=None)
    baseline=None
    def guard(phase):
        snap=snapshot(prior,identity,d+cfg,strings)
        emit("binding",phase=phase,**snap)
        if baseline is not None:
            need(snap["ports"]==baseline["ports"],f"{phase}: identity/binding drift")
        return snap
    try:
        baseline=guard("pre-open-passive")
        l=libusb()
        v=l.libusb_get_version().contents
        ver=(v.maj,v.minor,v.micro,v.nano)
        emit("runtime",libusb=ver)
        need(ver==(1,0,26,11724),"different runtime than T051")
        reply=acquire(l,d,guard,tag,r)
        r["decoded"]=decode(reply,tag,spec)
    except (OSError,ValueError,TypeError) as e:
        r["errors"].append(f"{type(e).__name__}: {e}")
    finally:
        if baseline is not None:
            try: guard("final-post-close-passive")
            except (OSError,ValueError) as e: r["errors"].append(f"after: {type(e).__name__}: {e}")
        emit("receipt",**r)
    return int(bool(r["errors"]))


if __name__=="__main__":
    try:
        sys.exit(main())
    except (OSError,ValueError,TypeError,KeyError,StopIteration) as error:
        emit("error",error=str(error))
        sys.exit(2)
