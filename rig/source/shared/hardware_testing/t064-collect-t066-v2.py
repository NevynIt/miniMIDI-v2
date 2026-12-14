#!/usr/bin/env python3
"""T064 T066-bound components. File-only audit CLI; no native dispatch."""
import ctypes as c
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import re
import stat
import struct
import subprocess
import sys
import time

# Only this application-level transfer may be submitted. No readout wire command.
SETUP=bytes.fromhex("405e4f5300020000")
TIMEOUT_MS=250
OLD_API="38629691d3045dc360dba76baa4aa9d3e11b694d150f0e12918ab5a17f0c5525"
OPENOCD="/usr/bin/openocd"
STOCK={
    OPENOCD:"60f73fc60399cf9335c3ddf04ec8627493a6fa6baa5e6197900e596e7443057f",
    "/usr/share/openocd/scripts/interface/cmsis-dap.cfg":"5ed9c067fe55b6c0ea04a8d9c1dd078a6afd4b8cafafcde39da211bcc175c657",
    "/usr/share/openocd/scripts/target/swj-dp.tcl":"aad132008735bbafea3d18a304632c638f0fb99bfc19530c9f577eda2b10410a",
}
PROBE="5044466888A8CC1C"
# Proposed T063 profile, not build-qualification or present bench state.
PROFILE=dict(path="3-1",bus=3,vid="cafe",pid="40f9",bcdDevice="0002",config=1,
             serial="5044187858B16B0C",product="MiniMIDI V2 EP0 Observe YD v1")
FIELD_NAMES=("phase","fault","unsafeHistory","matchedContext","setupSeq","epoch","pending","tag",
             "configured","started","last")
TARGET_TCL="""noinit
source /usr/share/openocd/scripts/interface/cmsis-dap.cfg
adapter serial 5044466888A8CC1C
adapter speed 1000
gdb_port disabled
tcl_port disabled
telnet_port disabled
reset_config none
transport select swd
source /usr/share/openocd/scripts/target/swj-dp.tcl
swj_newdap rp2040 cpu -expected-id 0x01002927
dap create rp2040.dap0 -chain-position rp2040.cpu -dp-id 0x01002927 -instance-id 0
target create rp2040.sram mem_ap -dap rp2040.dap0 -ap-num 0
echo "TARGET_NAMES=[target names]"
echo "TARGET_TYPE=[rp2040.sram cget -type]"
echo "DAP_NAMES=[dap names]"
if {[target names] ne "rp2040.sram" || [rp2040.sram cget -type] ne "mem_ap" ||
    [dap names] ne "rp2040.dap0"} {error "wrong dedicated MEM-AP configuration"}
"""


def us(): return time.monotonic_ns()//1000


def need(ok,message):
    if not ok: raise ValueError(message)


def sha(b): return hashlib.sha256(b).hexdigest()


def valid_map(x):
    """Validate a decoded map before creating child commands."""
    need(x.get("encoding")=="little" and set(x["windows"])=={"cookie","observer"},"bad map identity/windows")
    w=x["windows"]
    for k,i in w.items():
        a,n=i["address"],i["bytes"]
        need(type(a) is int and type(n) is int and a%4==n%4==0 and n>0 and
             0x20000000<=a<a+n<=0x20042000, f"{k} is not exact aligned RP2040 SRAM")
    o,b=w["observer"],w["cookie"]
    need(b["bytes"]==8 and o["bytes"]+b["bytes"]<=64,"set exceeds 64 B or cookie isn't 64 bit")
    need(b["address"]+8<=o["address"] or o["address"]+o["bytes"]<=b["address"],"overlapping read windows")
    fields=x["fields"]
    need(set(fields)==set(FIELD_NAMES),"wrong map semantic fields")
    used=set()
    for k,(off,n) in fields.items():
        need(type(off) is int and type(n) is int and n in (1,2,4,8) and 0<=off<=o["bytes"]-n,
             f"out of range field {k}")
        span=set(range(off,off+n))
        need(not (used & span),f"overlapping field {k}")
        used|=span
    e=x["enum"]
    need(set(e)=={"idle","observed","faultNone"} and e["idle"]!=e["observed"] and
         all(type(v) is int and v>=0 for v in e.values()),"bad field enum map")
    for k,field in (("idle","phase"),("observed","phase"),("faultNone","fault")):
        need(e[k] < (1<<(8*fields[field][1])),f"{k} doesn't fit mapped width")
    return sum(i["bytes"] for i in w.values())


def program(phase,layout):
    valid_map(layout)
    need(phase in ("pre","post"),"bad child phase")
    lines=[TARGET_TCL,"init"]
    for i in (1,2):
        for k in ("cookie","observer"):
            q=layout["windows"][k]; a,n=q["address"],q["bytes"]//4
            var=f"{k}{i}"
            lines.append(f"set {var} [rp2040.sram read_memory 0x{a:08x} 32 {n}]")
            lines.append(f'echo "T064_WORDS {phase} {i} {k} 0x{a:08x} {n} wall_us=[clock microseconds] ${var}"')
            lines.append(f'if {{[llength ${var}] != {n}}} {{error "short SRAM read"}}')
        if i==1:
            lines.append('if {[lindex $cookie1 0] == 0 && [lindex $cookie1 1] == 0} {error "zero boot cookie"}')
            lines.append("sleep 20")
    lines.append('if {$cookie1 ne $cookie2 || $observer1 ne $observer2} {error "SRAM sample drift"}')
    lines.extend((f'echo "T064_CHILD_DONE {phase}"',"shutdown",""))
    return "\n".join(lines)


WR=re.compile(r"^T064_WORDS (pre|post) ([12]) (cookie|observer) (0x[0-9a-f]{8}) ([0-9]+) wall_us=([0-9]+) (.*)$")


def read_child(out,phase,layout,synthetic):
    text=bytes.fromhex(out["combinedHex"]).decode("utf8","strict")
    need(not out["timedOut"] and out["rc"]==0 and out["endUs"]>=out["startUs"],
         f"{phase} MEM-AP child failed or timed out")
    for marker in ("TARGET_NAMES=rp2040.sram","TARGET_TYPE=mem_ap","DAP_NAMES=rp2040.dap0",
                   "shutdown command invoked",f"T064_CHILD_DONE {phase}"):
        need(text.splitlines().count(marker)==1,f"{phase} missing/duplicate native marker: {marker}")
    if not synthetic:
        need(text.count(f"serial={PROBE}")==1 and "clock speed 1000 kHz" in text and
             not re.search(r"^Error|Cortex-M|lockup|halted",text,re.M|re.I), f"{phase} wrong native adapter or target diagnostic")
    rows=[]
    for line in text.splitlines():
        if line.startswith("T064_WORDS"):
            m=WR.fullmatch(line)
            need(m is not None,f"{phase} malformed raw memory line")
            ph,i,k,a,n,t,words=m.groups()
            need(ph==phase,f"{phase} cross-child line")
            w=layout["windows"][k]
            words=[int(v,0) for v in words.split()]
            need(int(a,0)==w["address"] and len(words)==int(n)==w["bytes"]//4 and
                 all(0<=v<=0xffffffff for v in words),f"{phase} unexpected addressing/word count")
            rows.append(dict(set=int(i),window=k,address=a,widthBits=32,count=int(n),wallUs=int(t),words=words,
                             rawHex=struct.pack("<"+"I"*len(words),*words).hex()))
    need([(r["set"],r["window"]) for r in rows]==[(1,"cookie"),(1,"observer"),(2,"cookie"),(2,"observer")],
         f"{phase} expected exactly two ordered sets")
    need(all(a["wallUs"]<=b["wallUs"] for a,b in zip(rows,rows[1:])),f"{phase} raw clocks regress")
    need(rows[0]["rawHex"]==rows[2]["rawHex"] and rows[1]["rawHex"]==rows[3]["rawHex"],f"{phase} torn or evolving samples")
    cookie=int.from_bytes(bytes.fromhex(rows[0]["rawHex"]),"little")
    need(cookie!=0,f"{phase} zero boot cookie")
    b=bytes.fromhex(rows[1]["rawHex"])
    result={k:int.from_bytes(b[off:off+n],"little") for k,(off,n) in layout["fields"].items()}
    return dict(rawWords=rows,cookieHex=f"{cookie:016X}",record=result)


def clean_pre(s,l):
    need(s["phase"]==l["enum"]["idle"] and s["fault"]==l["enum"]["faultNone"] and
         not any(s[k] for k in ("unsafeHistory","matchedContext","pending","tag")), "dirty/non-idle baseline")
    top=(1<<(8*l["fields"]["setupSeq"][1]))-1
    need(0<=s["setupSeq"]<top and s["epoch"]>=1, "bad baseline setup seq/epoch or exhausted tag")


def clean_post(pre,post,l):
    a,b=pre["record"],post["record"]
    need(pre["cookieHex"]==post["cookieHex"],"per-entry cookie changed")
    need(b["phase"]==l["enum"]["observed"] and b["fault"]==l["enum"]["faultNone"] and
         b["unsafeHistory"]==b["pending"]==0 and b["matchedContext"]==1,
         "observer missing/dirty/incomplete")
    need(b["configured"]==1 and b["epoch"]==a["epoch"] and b["setupSeq"]==b["tag"]==a["setupSeq"]+1,
         "wrong exact epoch/config/setup increment/tag")
    need(0<b["started"]<=b["last"] and b["last"]-b["started"]<250000,
         "observer times invalid or deadline exceeded")


def execute(plan,backend,emit):
    """One parent owns all phases. Backend must expose only the scoped primitives."""
    layout=plan["layout"]
    n=2*valid_map(layout)
    need(n==112 and plan["maxBytes"]==224 and plan["maxSets"]==4 and plan["maxChildren"]==2,
         "wrong exact T066 two-child budget")
    need(plan["setupHex"]==SETUP.hex() and plan["timeoutMs"]==TIMEOUT_MS,"wrong exact setup plan")
    need(plan["origin"] in ("synthetic-only","native"),"unrecognized receipt origin")
    synthetic=plan["origin"]=="synthetic-only"
    r=dict(requestAttempted=False,hostStatusMatched=False,observerMatched=False,
           spentSramUpperBoundBytes=0,errors=[],endToEnd=False)
    initial=None
    h=None
    emit("plan",plan=plan)
    def binding(phase):
        value=backend.bind(h)
        emit("binding",phase=phase,handleId=1 if h is not None else None,observed=value)
        if initial is not None: need(value==initial,f"identity drift at {phase}")
        return value
    def child(phase):
        need((phase,r["spentSramUpperBoundBytes"]) in (("pre",0),("post",112)),
             "duplicate or out-of-order child")
        binding(phase+"-before-child")
        r["spentSramUpperBoundBytes"]+=n
        need(r["spentSramUpperBoundBytes"]<=224,"exact 224 B SRAM budget exceeded")
        sc=program(phase,layout)
        rows=backend.child(phase,sc)
        emit("memap-child",phase=phase,handleId=1,configText=sc,configSHA256=sha(sc.encode()),
             readLimitBytes=n,**rows)
        snap=read_child(rows,phase,layout,synthetic)
        binding(phase+"-after-child")
        emit("decoded-anchor",phase=phase,handleId=1,**snap)
        return snap
    try:
        initial=binding("before-open")
        h,receipt=backend.open()
        emit("handle-open",handleId=1,**receipt)
        need(h is not None and receipt["rc"]==0,"exact libusb open failed")
        binding("after-open")
        pre=child("pre")
        clean_pre(pre["record"],layout)
        binding("immediately-before-one-out")
        r["requestAttempted"]=True
        ret=backend.control(h)
        need(ret["endUs"]>=ret["startUs"],"host control timestamps regressed")
        emit("control",handleId=1,setupHex=SETUP.hex(),dataOutHex="",requestedLength=0,timeoutMs=TIMEOUT_MS,**ret)
        r["hostStatusMatched"]=ret["rc"]==0 and ret["actualLength"]==0 and not ret.get("error")
        if not r["hostStatusMatched"]:
            r["errors"].append("host no-data OUT did not return clean rc0")
        # A failed transfer never triggers another OUT. Preserve passive
        # retained evidence only if the binding remains certain.
        need(ret["rc"]!=-4,"libusb NO_DEVICE; no post child on uncertain identity")
        post=child("post")
        clean_post(pre,post,layout)
        r["observerMatched"]=True
    except (OSError,ValueError,TypeError,KeyError) as e:
        r["errors"].append(f"{type(e).__name__}: {e}")
    finally:
        if h is not None:
            try: binding("before-close")
            except (OSError,ValueError) as e: r["errors"].append(f"before-close: {e}")
            try:
                emit("handle-close",handleId=1,**backend.close(h))
            except (OSError,ValueError) as e:
                r["errors"].append(f"close: {e}")
            finally:
                h=None
            try: binding("after-close")
            except (OSError,ValueError) as e: r["errors"].append(f"after-close: {e}")
    r["endToEnd"]=r["hostStatusMatched"] and r["observerMatched"] and not r["errors"]
    emit("receipt",**r)
    return r


class StockChildren:
    """Reviewed subprocess component, not reachable from the offline CLI."""
    def __init__(self, path):
        self.path=Path(path).resolve(strict=True)
        for p,want in STOCK.items():
            need(sha(Path(p).read_bytes())==want,f"wrong stock executable/config: {p}")
    def child(self,phase,config):
        p=self.path/f"{phase}-session.cfg"
        with p.open("x") as f: f.write(config)
        argv=[OPENOCD,"-f",str(p)]
        begin=us()
        try:
            q=subprocess.run(argv,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=6,check=False,cwd=self.path)
            return dict(startUs=begin,endUs=us(),rc=q.returncode,timedOut=False,argv=argv,combinedHex=q.stdout.hex())
        except subprocess.TimeoutExpired as e:
            return dict(startUs=begin,endUs=us(),rc=None,timedOut=True,argv=argv,combinedHex=(e.stdout or b"").hex())


class StockControl:
    """Reviewed fixed one-shot stock libusb call component, uninvokable by main."""
    def __init__(self,libusb):
        self.l=libusb
        self.spent=False
    def control(self,h):
        need(not self.spent,"refused second control transfer")
        self.spent=True
        t=us()
        # Vendor / device recipient / OUT, no payload; NULL pointer wLength=0.
        rc=self.l.libusb_control_transfer(h,0x40,0x5e,0x534f,0x0200,None,0,TIMEOUT_MS)
        return dict(startUs=t,endUs=us(),rc=rc,actualLength=rc if rc>=0 else None,
                    error=None if rc>=0 else self.l.libusb_error_name(rc).decode())


def identity_snapshot(port):
    """No USB endpoint open. Capture expected sysfs birth and real char-node binding."""
    root=Path("/sys/bus/usb/devices")/port
    path=root.resolve(strict=True)
    s=path.stat()
    names=("busnum","devnum","dev","idVendor","idProduct","bConfigurationValue","serial","product","speed")
    fields={n:(path/n).read_text().rstrip("\n") for n in names}
    bus,addr=int(fields["busnum"]),int(fields["devnum"])
    raw=(path/"descriptors").read_bytes()
    need(len(raw)>=18 and raw[:2]==b"\x12\x01","wrong cached device descriptor")
    # USB iManufacturer=0 means no string, not an inaccessible promised attribute.
    if port=="3-1" and raw[14]==0:
        need(not (path/"manufacturer").exists(),"unexpected manufacturer projection for index zero")
        fields["manufacturer"]=None
    else:
        fields["manufacturer"]=(path/"manufacturer").read_text().rstrip("\n")
    node=Path(f"/dev/bus/usb/{bus:03d}/{addr:03d}")
    n=node.lstat()
    rdev=f"{os.major(n.st_rdev)}:{os.minor(n.st_rdev)}"
    need(path.name==port and path.parent.name=="usb3" and bus==3 and
         stat.S_ISCHR(n.st_mode) and rdev==fields["dev"],f"{port}: wrong exact char binding")
    need(root.resolve(strict=True)==path and path.stat().st_ino==s.st_ino and node.lstat().st_ino==n.st_ino and
         (path/"devnum").read_text().strip()==fields["devnum"],f"{port}: changed while sampling")
    return dict(path=str(path),sysDev=s.st_dev,sysInode=s.st_ino,fields=fields,usbfsPath=str(node),
                usbfsDev=n.st_dev,usbfsInode=n.st_ino,rdev=rdev,descriptorHex=raw.hex())


class GuardedStock(StockControl,StockChildren):
    """Native components only; no native CLI and no release in this source."""
    def __init__(self, path, api_path, expected_binding, descriptors):
        StockChildren.__init__(self,path)
        need(sha(Path(api_path).read_bytes())==OLD_API,"wrong audited libusb ABI wrapper")
        spec=importlib.util.spec_from_file_location("t052_api_only",api_path)
        self.api=importlib.util.module_from_spec(spec); spec.loader.exec_module(self.api)
        StockControl.__init__(self,self.api.libusb())
        v=self.l.libusb_get_version().contents
        self.version=(v.maj,v.minor,v.micro,v.nano)
        need(self.version==(1,0,26,11724),"not proven M5 libusb runtime")
        self.ctx=self.api.P()
        self.owner=None
        self.expected=expected_binding
        self.descriptors=descriptors
        y,z=expected_binding["yd"],expected_binding["zero"]
        a,p=y["fields"],z["fields"]
        self.address=int(a["devnum"])
        need(1<=self.address<=127 and a["busnum"]=="3" and a["bConfigurationValue"]=="1" and a["speed"]=="12" and
             [a[k] for k in ("idVendor","idProduct","serial","product")]==[PROFILE[k] for k in ("vid","pid","serial","product")]
             and y["descriptorHex"]==self.descriptors.hex() and self.descriptors[12:15]==bytes.fromhex("020000")
             and a["manufacturer"] is None,
             "not the separately verified T063 candidate boot")
        need([p[k] for k in ("busnum","idVendor","idProduct","serial")]==["3","2e8a","000c",PROBE],"wrong Zero boot anchor")
    def key(self,d):
        ports=(self.api.U8*8)()
        n=self.l.libusb_get_port_numbers(d,ports,len(ports))
        return self.l.libusb_get_bus_number(d),self.l.libusb_get_device_address(d),list(ports[:n]) if n>=0 else None
    def bind(self,h):
        y,z=(identity_snapshot(p) for p in ("3-1","3-2"))
        checked=dict(yd=y,zero=z)
        need(checked==self.expected,"current cached YD/Zero differs from verified boot/handle anchor")
        if h is not None:
            need(h is self.owner,"not the original libusb handle")
            d=self.l.libusb_get_device(h)
            need(self.key(d)==(3,self.address,[1]) and self.l.libusb_get_device_speed(d)==2,"cached same handle path/speed changed")
            v=self.api.Desc()
            need(self.l.libusb_get_device_descriptor(d,c.byref(v))==0 and v.wire()==self.descriptors[:18],
                 "cached same handle descriptor differs")
        return checked
    def open(self):
        need(self.owner is None and not self.ctx,"attempted another handle")
        started=us()
        rc=self.l.libusb_init(c.byref(self.ctx))
        if rc<0: return None,dict(startUs=started,endUs=us(),rc=rc,step="libusb_init")
        devlist=c.POINTER(self.api.P)()
        h=self.api.P()
        try:
            n=self.l.libusb_get_device_list(self.ctx,c.byref(devlist))
            need(n>=0,"libusb device list failed")
            chosen=[d for d in devlist[:n] if self.key(d)==(3,self.address,[1])]
            need(len(chosen)==1,"not exactly one candidate libusb device")
            self.bind(None)
            rc=self.l.libusb_open(chosen[0],c.byref(h))
            if rc==0: self.owner=h
            return self.owner,dict(startUs=started,endUs=us(),rc=rc,step="libusb_open_exact_usbfs_parent")
        finally:
            if devlist: self.l.libusb_free_device_list(devlist,1)
            if self.owner is None:
                self.l.libusb_exit(self.ctx)
                self.ctx=self.api.P()
    def control(self,h):
        need(h is self.owner,"wrong handle for sole transfer")
        return StockControl.control(self,h)
    def close(self,h):
        need(h is self.owner,"wrong handle closing")
        t=us()
        self.l.libusb_close(h)
        self.l.libusb_exit(self.ctx)
        self.owner=None; self.ctx=self.api.P()
        return dict(startUs=t,endUs=us(),api="void libusb_close")



MANIFEST_SHA="eb0bc065cbefa7c1ad5ac683f42401ec9a9a9a3d14f7159ef0ebba9ed2e81dd8"
ELF_SHA="b8149f61362ccd59e216d40cd2631b89bcdb5a5adf84e02a4bb4da7aa7171558"
UF2_SHA="879ae29a3e1f0ff193a439cfd3da08bc2909bbb39e013f9797929de7c539c4b5"
DESC_SHA="6065050e82b7cf93be461dadd6d497a88f9a222adbfa38ca0c31ee987d7e99e7"
LAYOUT_SHA="ed84436dce97cc2570a97dd1bb4befe8cc8e953cbed3ff4eed318e7760b2ab80"
SOURCE_MAP_SHA="fcd01f6b79c587171ebbeeca4b5bdac63218cfef9bf6574bca1e91d9968a127b"
PAYLOAD_SHA="6f92f2baea01ca7f096c3cd66312c409b10d2c17c7bf9ffb246a65d55e209448"
T066_FIELD_ALIAS=dict(phase="phase",fault="fault",unsafeHistory="unsafe_history",matchedContext="matched_context",
                      setupSeq="setup_seq",epoch="epoch",pending="pending",tag="tag",configured="configuration",
                      started="started",last="last")


def pinned(root,name,want):
    b=(root/name).read_bytes()
    need(sha(b)==want,f"not the exact T066 {name}")
    return b


def bind_exact_T066(root):
    root=Path(root)
    m=json.loads(pinned(root,"build-manifest.json",MANIFEST_SHA))
    x=json.loads(pinned(root,"sram-layout.json",LAYOUT_SHA))
    d=pinned(root,"linked-device-config.bin",DESC_SHA)
    p=json.loads(pinned(root,"payload.json",PAYLOAD_SHA))
    need(m["source_map_sha256"]==x["filemap_sha256"]==SOURCE_MAP_SHA and
         m["candidate"]==x["candidate"]=="T065-fcd01f6b" and m["build"]=="T066-fcd01f6b",
         "T066 build/source/map tie differs")
    need(m["artifacts"]["elf"]["sha256"]==x["elf_sha256"]==p["elf_sha256"]==ELF_SHA and
         m["artifacts"]["uf2"]["sha256"]==p["uf2_sha256"]==UF2_SHA,"wrong ELF/UF2 linkage")
    need(m["sram_layout"]["sha256"]==LAYOUT_SHA and m["payload"]["sha256"]==PAYLOAD_SHA and
         m["linked_descriptors"]["bytes"]==p["linked_descriptors"]["bytes"]==len(d)==52 and
         m["linked_descriptors"]["sha256"]==p["linked_descriptors"]["sha256"]==DESC_SHA,"wrong descriptor/layout linkage")
    need(d[:18]==bytes.fromhex(p["linked_descriptors"]["device_hex"]) and
         d[18:]==bytes.fromhex(p["linked_descriptors"]["configuration_hex"]) and
         d[8:17]==bytes.fromhex("fecaf9400200000102") and
         p["linked_descriptors"]["product"]==PROFILE["product"] and p["linked_descriptors"]["setup_hex"]==SETUP.hex(),
         "exact T066 profile/setup differs")
    wn={k:dict(address=w["address"],bytes=w["bytes"]) for k,w in x["windows"].items()}
    need(wn==dict(cookie=dict(address=0x200014b8,bytes=8),observer=dict(address=0x200014c0,bytes=48)),
         "unexpected exact aligned cookie/observer windows")
    en=dict(idle=x["enums"]["phase"]["E0_IDLE"],observed=x["enums"]["phase"]["E0_OBSERVED"],
            faultNone=x["enums"]["fault"]["E0_NONE"])
    fields={canon:x["fields"][origin] for canon,origin in T066_FIELD_ALIAS.items()}
    for k,(off,n) in fields.items():
        f=x["field_details"][T066_FIELD_ALIAS[k]]
        need((off,n)==(f["offset"],f["bytes"]),f"inconsistent exact raw map {k}")
    layout=dict(encoding=x["endian"],windows=wn,fields=fields,enum=en,layoutSourceSHA256=LAYOUT_SHA)
    need(valid_map(layout)==56 and x["read_bytes_per_set"]==56 and x["bytes_if_four_sets"]==224 and
         (x["maximum_sets"],x["max_bytes_per_set"])==(4,64) and fields["configured"]==[20,4] and
         en==dict(idle=0,observed=10,faultNone=0),"wrong exact T066 interpreted layout")
    return dict(origin="offline-file-binding-only",collectorVersion="T064-T066-v2",
                candidate=dict(build=m["build"],source=m["candidate"],manifestSHA256=MANIFEST_SHA,elfSHA256=ELF_SHA,
                    uf2SHA256=UF2_SHA,descriptorSHA256=DESC_SHA,layoutSHA256=LAYOUT_SHA,sourceMapSHA256=SOURCE_MAP_SHA),
                layout=layout,profile=PROFILE,linkedDescriptorHex=d.hex(),setupHex=SETUP.hex(),timeoutMs=TIMEOUT_MS,
                exactSetBytes=56,maxSets=4,maxChildren=2,maxBytes=224,exactMaximumReadBytes=224,
                maxHandles=1,maxOut=1,nativeReady=False)


def execute_T066_model(root, backend, emit):
    """Use the exact Builder map, but only with a model backend. No live dispatch."""
    need(not isinstance(backend,(GuardedStock,StockChildren,StockControl)),
         "offline entry rejects native components")
    plan=bind_exact_T066(root)
    plan.update(origin="synthetic-only",modelOnly=True,hostLifecycle=None,
                loadReceipt=None,bootReceipt=None)
    return execute(plan,backend,emit)


if __name__=="__main__":
    if len(sys.argv)==3 and sys.argv[1]=="--audit-only":
        print(json.dumps(bind_exact_T066(sys.argv[2]),indent=2))
    else:
        sys.exit("T064 offline only: native entrypoint/boot metadata and separate live release absent")
