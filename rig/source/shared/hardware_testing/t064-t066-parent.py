#!/usr/bin/env python3
"""T063 exact one-parent witness only. Requires separate authorization; no firmware load or boot."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
import time

COLLECTOR="33d56d2bf91a1e1c997ca2e4532556ea9206c37b04e0dc0f8cdb312575fa0438"
ZERO_DESC="f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a"
BOOT_SCHEMA="T064-T066-verified-boot-v1"
PINS=dict(writeStart=0x10000000,writeEnd=0x10006000,verifyBytes=21760,unverifiedZeroTailBytes=2816)
KNOWN_WARNING="Warn : Could not determine executable path, using configured BINDIR."
MARKERS=("TARGET_NAMES=rp2040.sram","TARGET_TYPE=mem_ap","DAP_NAMES=rp2040.dap0","shutdown command invoked")

def emit(kind,**row):
    print(json.dumps(dict(kind=kind,origin="native",us=time.monotonic_ns()//1000,**row),
                     separators=(",",":")),flush=True)

def need(x,message):
    if not x: raise ValueError(message)

def module(path):
    import hashlib
    raw=Path(path).read_bytes()
    need(hashlib.sha256(raw).hexdigest()==COLLECTOR,"wrong exact T066 collector")
    # Execute the very bytes checked, without pyc/import source substitution.
    from types import ModuleType
    m=ModuleType("t064_exact")
    exec(compile(raw,str(path),"exec"),m.__dict__)
    return m

def admit_boot(a,plan,args):
    raw=Path(args.boot).read_bytes()
    need(a.sha(raw)==args.boot_sha256,"wrong separately reviewed boot receipt bytes")
    q=json.loads(raw)
    need(q["schema"]==BOOT_SCHEMA and q["candidate"]==plan["candidate"] and q["footprint"]==PINS,
         "wrong exact independently verified load/boot handoff")
    need(q["writer"]["clean"] is True and q["reset"]["clean"] is True and
         a.sha(Path(args.writer_log).read_bytes())==q["writer"]["rawSHA256"] and
         a.sha(Path(args.reset_log).read_bytes())==q["reset"]["rawSHA256"],
         "raw load/reset log missing, changed or not accepted")
    # These are integrity dependencies from the independent load/boot, not
    # claims that a text marker alone constitutes a verified flash or reset.
    b=q["binding"]
    need(set(b)=={"yd","zero"},"boot binding missing exact YD and Zero")
    y,z=b["yd"],b["zero"]
    need(y["descriptorHex"]==plan["linkedDescriptorHex"] and y["fields"]["manufacturer"] is None and
         a.sha(bytes.fromhex(z["descriptorHex"]))==ZERO_DESC and
         (z["sysDev"],z["sysInode"],z["usbfsDev"],z["usbfsInode"],z["rdev"])==(158,458308,7,2425,"189:297"),
         "boot binding descriptors/probe do not match exact anchors")
    for p,r in (("3-1",y),("3-2",z)):
        f=r["fields"]; addr=int(f["devnum"])
        need(Path(r["path"]).parts[-2:]==("usb3",p) and f["devnum"]==str(addr) and 1<=addr<=127 and
             f["busnum"]=="3" and f["bConfigurationValue"]=="1" and f["speed"]=="12" and
             r["usbfsPath"]==f"/dev/bus/usb/003/{addr:03d}" and r["rdev"]==f["dev"]==f"189:{256+addr-1}" and
             all(type(r[k]) is int and r[k]>0 for k in ("sysDev","sysInode","usbfsDev","usbfsInode")),
             f"invalid boot binding {p}")
    need(tuple(z["fields"][k] for k in ("devnum","idVendor","idProduct","product","serial"))
         ==("42","2e8a","000c","Debugprobe on Pico (CMSIS-DAP)",a.PROBE),"wrong exact Zero")
    need(tuple(y["fields"][k] for k in ("idVendor","idProduct","product","serial"))
         ==tuple(a.PROFILE[k] for k in ("vid","pid","product","serial")),"wrong exact T066 identity")
    need(y["fields"]["devnum"] not in (str(q["rom"]["devnum"]),"68") and
         y["sysInode"] not in (q["rom"]["sysInode"],1409138),"not a fresh app incarnation after ROM")
    return q

def scope_tcl(b):
    # Only passive sysfs/usbfs metadata; never opens a USB character node here.
    t=["proc t064_scope {label} {"]
    for p,r in (("3-1",b["yd"]),("3-2",b["zero"])):
        root=f"/sys/bus/usb/devices/{p}"
        t += [f"file stat {root} s",f'file stat {r["usbfsPath"]} n',
              f'if {{$s(dev) != {r["sysDev"]} || $s(ino) != {r["sysInode"]} || '
              f'$n(dev) != {r["usbfsDev"]} || $n(ino) != {r["usbfsInode"]} || '
              f'($n(mode) & 61440) != 8192}} {{error "T064 {p} incarnation drift"}}']
        for field in ("devnum","bConfigurationValue","dev"):
            val=r["fields"][field]  # inputs admitted with numeric/colon-only grammar
            t += [f"set f [open {root}/{field} r]",'set v [string trimright [read $f 32] "\\n"]',
                  "close $f",f'if {{$v ne "{val}"}} {{error "T064 {p} {field} drift"}}']
    t += ['echo "T064_SCOPE $label wall_us=[clock microseconds]"',"}"]
    return "\n".join(t)+"\n"

def with_scope(base,binding):
    need(base.count("\ninit\n")==1 and base.count("rp2040.sram read_memory")==4,"wrong base child shape")
    base=base.replace("\ninit\n","\n"+scope_tcl(binding)+"t064_scope before-init\ninit\nt064_scope after-init\n")
    labels=iter(("before-cookie1","before-observer1","before-cookie2","before-observer2"))
    lines=[]
    for line in base.splitlines():
        if "rp2040.sram read_memory" in line: lines.append("t064_scope "+next(labels))
        if line.startswith('echo "T064_CHILD_DONE '): lines.append("t064_scope before-shutdown")
        lines.append(line)
    return "\n".join(lines)+"\n"

def console_check(raw,configured_only):
    s=raw.decode("utf8","strict")
    lines=s.splitlines()
    need(lines.count("Open On-Chip Debugger 0.12.0")==1 and all(lines.count(m)==1 for m in MARKERS),
         "incomplete/wrong stock config or shutdown")
    for line in lines:
        if re.search(r"^Warn|^Error|failed|unable|lockup|halted|Cortex-M",line,re.I):
            need(line==KNOWN_WARNING,"unexpected OpenOCD diagnostic: "+line)
    if configured_only:
        need(not any(k in s for k in ("T064_SCOPE","T064_WORDS","serial=","SWD DPIDR","Interface Initialised")),
             "config-only output shows unexpected access")
    else:
        need(lines.count("Info : SWD DPIDR 0x0bc12477, DLPIDR 0x00000001")==1,"wrong live SWD ID")
        got=[line.split()[1] for line in lines if line.startswith("T064_SCOPE ")]
        need(got==["before-init","after-init","before-cookie1","before-observer1","before-cookie2",
                  "before-observer2","before-shutdown"],"missing/extra/reordered child binding checks")

def main(argv=None):
    p=argparse.ArgumentParser()
    p.add_argument("--collector",required=True); p.add_argument("--artifacts",required=True)
    for k in ("abi","boot","boot-sha256","writer-log","reset-log","job"):
        p.add_argument("--"+k)
    # Modes are literal leading argv tokens; audit has no stock init or USB library load.
    argv=list(sys.argv[1:] if argv is None else argv)
    if not argv or argv[0] not in ("--audit-files","--one-out-authorized"):
        p.error("first argument must be --audit-files or --one-out-authorized")
    mode=argv[0]
    args=p.parse_args(argv[1:])
    a=module(args.collector)
    plan=a.bind_exact_T066(args.artifacts)
    if mode=="--audit-files":
        need(not any(getattr(args,k) for k in ("abi","boot","boot_sha256","writer_log","reset_log","job")),
             "file audit takes only collector and artifacts")
        print(json.dumps(plan,sort_keys=True))
        return 0
    need(all(getattr(args,k) for k in ("abi","boot","boot_sha256","writer_log","reset_log","job")),
         "one OUT requires separate boot/log/ABI/job args")
    q=admit_boot(a,plan,args)
    need(a.sha(Path(args.abi).read_bytes())==a.OLD_API,"wrong stock ABI wrapper")
    job=Path(args.job).resolve()
    job.mkdir(mode=0o700)  # Fail on existing workspace. No retry.
    plan.update(origin="native",bootReceiptSHA256=args.boot_sha256,
                bootReceipt=q,collectorSHA256=COLLECTOR,parentSHA256=a.sha(Path(__file__).read_bytes()),
                hostLifecycle=None,nativeReady=True)
    emit("admission",candidate=plan["candidate"],bootReceiptSHA256=args.boot_sha256,
         plannedBinding=q["binding"],approvedReadLimitBytes=224)
    class Backend(a.GuardedStock):
        def bind(self,h):
            start=a.us()
            try:
                seen=super().bind(h)
            except (OSError,ValueError) as err:
                emit("binding-failure",startUs=start,endUs=a.us(),handleId=1 if h is not None else None,error=str(err))
                raise
            if h is not None:
                # These are retained/cached facts, not GET_DESCRIPTOR transfers.
                emit("cached-handle-identity",handleId=1,startUs=start,endUs=a.us(),bus=3,address=self.address,
                     portNumbers=[1],speed="FS",deviceHex=self.descriptors[:18].hex())
            return seen
        def child(self,phase,base):
            cfg=with_scope(base,q["binding"])
            return dict(executedConfigText=cfg,executedConfigSHA256=a.sha(cfg.encode()),
                        **super().child(phase,cfg))
    backend=Backend(job,args.abi,q["binding"],bytes.fromhex(plan["linkedDescriptorHex"]))
    emit("runtime",libusb=backend.version,abiWrapperSHA256=a.OLD_API,stockSHA256=a.STOCK)
    # This invokes only 'noinit', configuration declarations and shutdown.
    cfg=a.TARGET_TCL+"\nshutdown\n"
    cf=job/"config-only.cfg"
    with cf.open("x") as f: f.write(cfg)
    cmd=[a.OPENOCD,"-f",str(cf)]
    t=a.us()
    try:
        r=subprocess.run(cmd,cwd=job,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=6,check=False)
    except subprocess.TimeoutExpired as e:
        emit("config-only",argv=cmd,config=cfg,startUs=t,endUs=a.us(),rc=None,timedOut=True,
             combinedHex=(e.stdout or b"").hex())
        raise
    emit("config-only",argv=cmd,config=cfg,configSHA256=a.sha(cfg.encode()),startUs=t,endUs=a.us(),
         rc=r.returncode,timedOut=False,combinedHex=r.stdout.hex())
    need(r.returncode==0,"stock config-only preflight failed")
    console_check(r.stdout,True)
    def receive(kind,**row):
        emit(kind,**row)  # Preserve original output before deciding whether to stop.
        if kind=="memap-child":
            console_check(bytes.fromhex(row["combinedHex"]),False)
    r=a.execute(plan,backend,receive)
    return 0 if r["endToEnd"] else 1

if __name__=="__main__":
    try:
        sys.exit(main())
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        emit("stop",stage="parent-preflight-or-runner",error=f"{type(e).__name__}: {e}")
        sys.exit(2)
