#!/usr/bin/env python3
"""T067: two separate invocations. Exact authorized verify-load OR conditional normal boot."""
import base64, hashlib, json, os, re, runpy, shutil, struct, subprocess, sys, time
from pathlib import Path

H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
E=H.parent/"environment/T016"
B=H.parent/"builder/T066-fcd01f6b"
A=H/"T067-load-native"
D=H/"T067-boot-native"
UF2="879ae29a3e1f0ff193a439cfd3da08bc2909bbb39e013f9797929de7c539c4b5"
HELPER="a31c7b86759fd168ab445cc0df2ce33eb6be39be9d5380e1a77b9875d13cb750"
OPEN="/usr/bin/openocd"
PRIOR="ec9e84ff269f45d7012500ee290b6db22e4caa361cf5dff49dc5545f23d26ace"
COLLECTOR="33d56d2bf91a1e1c997ca2e4532556ea9206c37b04e0dc0f8cdb312575fa0438"
FOOT=dict(writeStart=0x10000000,writeEnd=0x10006000,verifyBytes=21760,unverifiedZeroTailBytes=2816)
OLD_ADDR="68"
SERIAL="E0C9125B0D9B"
EXPECTED_PC="pc=0x000000ea xPSR=0xf1000000"
OK_WARNING="Warn : Could not determine executable path, using configured BINDIR."
def need(x,e):
    if not x: raise ValueError(e)
def sha(b): return hashlib.sha256(b).hexdigest()
def pin(p,s):
    b=Path(p).read_bytes()
    need(sha(b)==s,f"wrong hash {p}")
    return b
def event(kind,**x):
    print(json.dumps(dict(kind=kind,us=time.monotonic_ns()//1000,**x),separators=(",",":")),flush=True)
def save(p,x):
    with p.open("x") as f: json.dump(x,f,separators=(",",":")); f.write("\n")
def run(work,log,argv,timeout=8,separate=False):
    event("command",argv=argv,raw=str(log),timeoutSec=timeout)
    err=log.with_suffix(".stderr") if separate else None
    with log.open("xb") as f:
        if err:
            with err.open("xb") as e:
                q=subprocess.run(argv,cwd=work,stdout=f,stderr=e,timeout=timeout,check=False)
        else:
            q=subprocess.run(argv,cwd=work,stdout=f,stderr=subprocess.STDOUT,timeout=timeout,check=False)
    b=log.read_bytes()
    event("command-return",rc=q.returncode,raw=str(log),size=len(b),sha256=sha(b),
          stderrSize=err.stat().st_size if err else None)
    need(q.returncode==0,f"command failed {log} rc={q.returncode}")
    if err: need(err.stat().st_size==0,"unexpected command stderr: "+str(err))
    return b
def check_writer(raw):
    rows=[x.strip() for x in raw.decode("utf8","strict").replace("\r","\n").splitlines() if x.strip()]
    need(rows and rows[-1]=="OK","missing final literal OK")
    pairs=[]
    for row in rows[:-1]:
        m=re.fullmatch(r"(Loading into Flash|Verifying Flash):[ ]*\[[= ]+\][ ]*([0-9]{1,3})%",row)
        need(m is not None,f"unexpected stock writer output: {row}")
        pairs.append((m[1],int(m[2])))
    load=[v for k,v in pairs if k=="Loading into Flash"]; ver=[v for k,v in pairs if k=="Verifying Flash"]
    need(load and ver and load==sorted(load) and ver==sorted(ver) and load[-1]==ver[-1]==100
         and [k for k,_ in pairs]==["Loading into Flash"]*len(load)+["Verifying Flash"]*len(ver),
         "missing ordered complete loading and verification bars")
    return dict(loadRecords=len(load),verifyRecords=len(ver),lastLoad=load[-1],lastVerify=ver[-1],final="OK")
def ocd(work,log,mode):
    argv=[OPEN,"-c","noinit","-f","/usr/share/openocd/scripts/interface/cmsis-dap.cfg",
          "-c","adapter serial 5044466888A8CC1C"]
    if mode=="enter": argv+=["-c","set USE_CORE 0"]
    argv+=["-f","/usr/share/openocd/scripts/target/rp2040.cfg","-c","adapter speed 1000",
           "-c","gdb_port disabled","-c","tcl_port disabled","-c","telnet_port disabled"]
    if mode=="boot": argv+=["-c","init","-c","reset run","-c","shutdown"]
    else: argv+=["-f",str(work/"t019-sram.tcl"),"-c","t019_"+mode]
    log=run(work,log,argv).decode("utf8","strict")
    need(log.count("serial=5044466888A8CC1C")==1 and log.splitlines().count("shutdown command invoked")==1
         and "clock speed 1000 kHz" in log,"missing exact adapter/shutdown")
    for line in log.splitlines():
        if re.search(r"^Warn|^Error|T019_STOP|failed|unable|cannot|lockup",line,re.I):
            need(line==OK_WARNING,f"unexpected OpenOCD diagnostic: {line}")
    l0=f"T019_HALTED_THREAD_CHECK rp2040.core0 {EXPECTED_PC}"
    l1=f"T019_HALTED_THREAD_CHECK rp2040.core1 {EXPECTED_PC}"
    if mode=="stage":
        need(log.count("T019_FRESH_RESET_HALT_ONCE")==1 and log.count("T019_SRAM_DUMP_DONE")==1 and
             log.splitlines().count(l0)==log.splitlines().count(l1)==2,"missing exact dual halt/stage")
    elif mode=="enter":
        need(log.count("T019_RESUME_CORE0_ONCE")==log.count("T019_RESUME_RETURNED")==1 and
             log.splitlines().count(l0)==1 and "rp2040.core1" not in log,"missing exact core0-only resume")
def read_audit():
    pin(H/"t064-collect-t066-v2.py",COLLECTOR)
    m=runpy.run_path(str(H/"t064-collect-t066-v2.py"))
    for p,s in {**m["STOCK"],"/usr/share/openocd/scripts/target/rp2040.cfg":
          "3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346"}.items(): pin(p,s)
    plan=m["bind_exact_T066"](B)
    uf2=base64.b64decode(b"".join(pin(B/"ep0yd_link.uf2.b64",
          "a3bc3bc3c2fc01451a98576c67118a4517b916efe4f158a7114f00d0b0c432e0").split()),validate=True)
    need(len(uf2)==43520 and sha(uf2)==UF2,"incorrect exact UF2")
    chunks=[]
    for i in range(85):
        b=uf2[i*512:(i+1)*512]
        need(struct.unpack_from("<8I",b)==(0x0a324655,0x9e5d5157,0x2000,0x10000000+256*i,256,i,85,0xe48bff56)
             and struct.unpack_from("<I",b,508)==(0x0ab16f30,),f"bad UF2 block {i}")
        chunks.append(b[32:288])
    need(sha(b"".join(chunks))=="3720761480cb384a7ae0b801354290429f56b01b9d5a636082d67e378a4ad559",
         "bad exact UF2 pad/payload")
    prior=json.loads(pin(H/"T061-native/inventory-after.json",PRIOR))
    return m,plan,uf2,prior
def match_prior(x,y):
    return all(x[k]==y[j] for k,j in zip(
         ("path","sysDev","sysInode","usbfsPath","usbfsDev","usbfsInode","rdev","descriptorHex"),
         ("path","fsDev","inode","node","nodeDev","nodeInode","nodeRdev","descriptorHex"))) and (
         {k:v for k,v in x["fields"].items() if k!="manufacturer"}==y["fields"])
def snap_stable(snapshot,p):
    x,y=snapshot(p),snapshot(p)
    need(x==y,f"{p} drift within passive bracket")
    return x
def zero(m,prior):
    z=snap_stable(m["identity_snapshot"],"3-2")
    need(match_prior(z,prior["zero"]),"Zero guard mismatch")
    return z
def old(m,prior):
    y=snap_stable(m["identity_snapshot"],"3-1")
    need(match_prior(y,prior["yd"]),"not exact T061 post-cut 003:068")
    for r in prior["strings"].values():
        p=Path(r["path"])
        need(p.resolve(strict=True).parent.parent==Path(y["path"]) and p.read_bytes().hex()==r["actualHex"],
             "T057 string changed")
    need(y==m["identity_snapshot"]("3-1"),"r2v2 changed during string reads")
    return y
def await_fresh(log,m,prior,incumbent,what):
    # Briefly wait for absent/incomplete sysfs; no command or transition to cure it.
    root=Path("/sys/bus/usb/devices/3-1")
    cfg=m["PROFILE"]
    expect=("2e8a","0003","RP2 Boot",SERIAL) if what=="ROM" else tuple(cfg[k] for k in ("vid","pid","product","serial"))
    until=time.monotonic()+10
    with log.open("x") as f:
        def row(**x):
            print(json.dumps(dict(us=time.monotonic_ns()//1000,**x)),file=f,flush=True)
        while time.monotonic()<until:
            try:
                z=zero(m,prior)
                r=root.resolve(strict=True); s=r.stat()
                key=lambda n:(r/n).read_text().rstrip("\n")
                dev=key("devnum")
                if dev==incumbent["fields"]["devnum"]:
                    need(s.st_ino==incumbent["sysInode"] and key("idVendor")==incumbent["fields"]["idVendor"] and
                         key("idProduct")==incumbent["fields"]["idProduct"],"new occupant at incumbent address")
                    row(state="incumbent-listed",address=dev,inode=s.st_ino)
                else:
                    vid,pid=key("idVendor"),key("idProduct")
                    row(state="other-address",address=dev,inode=s.st_ino,vid=vid,pid=pid)
                    need((vid,pid)==expect[:2] and s.st_ino!=incumbent["sysInode"] and dev!=OLD_ADDR,
                         "unexpected/reused 3-1 incarnation")
                    c=key("bConfigurationValue")
                    if c.strip():
                        need(c=="1","unexpected configured value")
                        y=snap_stable(m["identity_snapshot"],"3-1")
                        a=y["fields"]
                        need(y["sysInode"]==s.st_ino and a["devnum"]==dev and a["speed"]=="12" and
                             tuple(a[k] for k in ("idVendor","idProduct","product","serial"))==expect,
                             "fresh wrong or changed tuple")
                        row(state="candidate-configured",yd=y,zero=z)
                        return y
            except FileNotFoundError as e:
                # A missing probe is not part of legitimate target enumeration.
                zero(m,prior)
                row(state="yd-absent-or-incomplete",error=str(e))
            time.sleep(.025)
    raise TimeoutError("no fresh configured "+what+" in bounded passive observation")
def rom(m,prior,work,want=None):
    z=zero(m,prior)
    y=snap_stable(m["identity_snapshot"],"3-1")
    ref=pin(H/"T019-native/rom-descriptors.hex","227797fcc3136c9552b4a5a74089fc31849bbdc7f9830b5b791100107f79da05")
    f=y["fields"]
    need(f["devnum"]!=OLD_ADDR and f["bConfigurationValue"]=="1" and f["speed"]=="12" and
         tuple(f[k] for k in ("idVendor","idProduct","product","serial"))==("2e8a","0003","RP2 Boot",SERIAL) and
         y["descriptorHex"]==ref.decode().strip(),"wrong exact same-port PICOBOOT-only ROM")
    now=dict(yd=y,zero=z)
    need(want is None or now==want,"ROM/Zero changed from exact prior anchor")
    return now
def load(m,plan,uf2,prior,work):
    p=shutil.which("picotool")
    need(p is not None,"missing stock picotool")
    v=run(work,work/"picotool-version.log",[p,"version"]).decode()
    need(v.startswith("picotool v2.2.0 "),"not stock 2.2.0")
    helper=base64.b64decode((E/"t016_bootsel.bin.b64").read_bytes())
    need(len(helper)==64 and sha(helper)==HELPER,"wrong known SRAM helper")
    (work/"bootsel.bin").write_bytes(helper)
    (work/"candidate.uf2").write_bytes(uf2)
    for source,name,digest in ((H/"t019-sram.tcl","t019-sram.tcl","492d1cf19c4b195fa456f6cb0868faf6130d282d81c6821957bf2aef19db9c89"),
                               (E/"rom-idle.py","rom-idle.py","5b5fbcc9501458d56fccce3d81132ec09b9b01bbbc048a969f204f5feca42754"),
                               (H/"t017-rom-guard.py","rom-guard.py","d09254e6475064e871720a36bfda9b62c605557d9739e5f55dbd77c99a520caf")):
        (work/name).write_bytes(pin(source,digest))
    anchor=dict(yd=old(m,prior),zero=zero(m,prior))
    save(work/"old-binding.json",anchor)
    need(old(m,prior)==anchor["yd"] and zero(m,prior)==anchor["zero"],"drift before reset halt")
    ocd(work,work/"openocd-stage.log","stage")
    need(pin(work/"sram-readback.bin",HELPER)==helper,"SRAM helper readback differs")
    try:
        # ENOENT on the whole old port is the allowed deliberate departure.
        Path("/sys/bus/usb/devices/3-1").resolve(strict=True)
    except FileNotFoundError:
        event("old-target-not-listed-after-reset-halt")
    else:
        need(old(m,prior)==anchor["yd"],"old/listed identity changed during halt")
    need(zero(m,prior)==anchor["zero"],"probe changed before core0 entry")
    ocd(work,work/"openocd-resume.log","enter")
    discovered=await_fresh(work/"rom-samples.jsonl",m,prior,anchor["yd"],"ROM")
    seen=rom(m,prior,work)
    need(discovered==seen["yd"],"ROM changed after configured observation")
    ri=run(work,work/"rom-tuple.json",[sys.executable,"-I","-B","rom-guard.py",OLD_ADDR],separate=True)
    tup=json.loads(ri)
    addr=seen["yd"]["fields"]["devnum"]
    need(tup["address"]==int(addr) and tup["interface"]==0 and tup["serial"]==SERIAL and
         not tup["msc"],"descriptor selection mismatch")
    need(rom(m,prior,work,seen)==seen,"before CMD_STATUS drift")
    idle=run(work,work/"rom-idle.json",[sys.executable,"-I","-B","rom-idle.py","--address",addr,
              "--serial",SERIAL,"--interface","0"],separate=True)
    need(json.loads(idle)==dict(result="fresh_idle",port="3-1",bus=3,address=int(addr),serial=SERIAL,interface=0,
              token=0,status=0,command=0,in_progress=0,status_hex="00"*16),"not exact raw 16-byte fresh idle")
    pin(work/"candidate.uf2",UF2)
    need(rom(m,prior,work,seen)==seen,"drift before writer")
    w=run(work,work/"picotool-load-raw.log",[p,"load","-v","candidate.uf2","--bus","3","--address",addr,"--vid","0x2e8a"],30)
    summary=check_writer(w)
    rom(m,prior,work,seen)
    doc=dict(candidate=plan["candidate"],footprint=FOOT,romBinding=seen,writer=dict(clean=True,rawSHA256=sha(w)),
             writerSummary=summary,idleSHA256=sha(idle))
    save(work/"writer-pass.json",doc)
    event("verified-load-only",footprint=FOOT,summary=summary,romAddress=addr,writerSHA256=sha(w),
          checkpointSHA256=sha((work/"writer-pass.json").read_bytes()))
def boot(m,plan,prior,work,gate,status):
    q=json.loads(pin(A/"writer-pass.json",gate))
    need(q["candidate"]==plan["candidate"] and q["footprint"]==FOOT and q["writer"]["clean"] is True,
         "wrong accepted writer checkpoint")
    need(pin(A/"runner-status.txt",status).decode()=="runner_exit=0; timed_out=false; truncated=false\n",
         "unclean outer writer status")
    w=pin(A/"picotool-load-raw.log",q["writer"]["rawSHA256"])
    need(check_writer(w)==q["writerSummary"],"writer summary changed")
    same=rom(m,prior,work,q["romBinding"])
    save(work/"before-reset-rom.json",same)
    ocd(work,work/"openocd-reset-run.log","boot")
    y=await_fresh(work/"boot-samples.jsonl",m,prior,same["yd"],"app")
    need(y["descriptorHex"]==plan["linkedDescriptorHex"] and y["fields"]["manufacturer"] is None,
         "wrong actual 52-byte inert descriptor or manufacturer")
    z=zero(m,prior)
    need(z==same["zero"] and y==snap_stable(m["identity_snapshot"],"3-1"),"fresh app/probe became unstable")
    d=dict(schema="T064-T066-verified-boot-v1",candidate=plan["candidate"],footprint=FOOT,
           writer=q["writer"],reset=dict(clean=True,rawSHA256=sha((work/"openocd-reset-run.log").read_bytes())),
           rom=dict(devnum=int(same["yd"]["fields"]["devnum"]),sysInode=same["yd"]["sysInode"]),
           binding=dict(yd=y,zero=z))
    save(work/"verified-boot.json",d)
    event("fresh-boot-only",address=y["fields"]["devnum"],identity=d["binding"],
          bootSHA256=sha((work/"verified-boot.json").read_bytes()),observerInvoked=False)
def main():
    args=sys.argv[1:]
    m,p,u,prior=read_audit()
    if args==["--audit-only"]:
        event("file-only",candidate=p["candidate"],footprint=FOOT); return
    need(args==["--load-only"] or len(args)==3 and args[0]=="--boot-only","wrong exact authorized stage")
    work=A if args[0]=="--load-only" else D
    work.mkdir(mode=0o700)
    event("phase",mode=args[0],sourceSHA256=sha(Path(__file__).read_bytes()),candidate=p["candidate"],footprint=FOOT)
    if args[0]=="--load-only": load(m,p,u,prior,work)
    else: boot(m,p,prior,work,args[1],args[2])
if __name__=="__main__":
    try: main()
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        event("stop",error=f"{type(e).__name__}: {e}")
        sys.exit(1)
