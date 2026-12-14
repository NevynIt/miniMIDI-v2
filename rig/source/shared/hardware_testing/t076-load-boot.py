#!/usr/bin/env python3
"""T076 exact T075: two separate invocations. Exact authorized verify-load OR conditional normal boot."""
import base64, hashlib, json, os, re, runpy, shutil, struct, subprocess, sys, time
from pathlib import Path

H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
E=H.parent/"environment/T016"
B=H.parent/"builder/T075-022524f2ba6c"
A=H/"T076-load-native"
D=H/"T076-boot-native"
UF2="85d1f2a994702d7236d372734176017aec6e10e3f0c3e5b84b9e90452ab73a63"
HELPER="a31c7b86759fd168ab445cc0df2ce33eb6be39be9d5380e1a77b9875d13cb750"
OPEN="/usr/bin/openocd"
PRIOR="369be5be774694fa0ce43e3377411a62e2924d0dbc75604ff640caf5690952ef"
COLLECTOR="33d56d2bf91a1e1c997ca2e4532556ea9206c37b04e0dc0f8cdb312575fa0438"
FOOT=dict(start=0x10000000,verifyEnd=0x10008f00,verifyBytes=36608,writeEnd=0x10009000,
          sectors=9,unverifiedZeroTailBytes=256)
OLD_ADDR="70"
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
    plan=json.loads(pin(H/"T075-runner/T075-independent-payload.json",
        "d64d08a07b31944ace4e3469fcac957c159c18f9199b36cc6ef289a0dd809340"))
    can=plan["candidate"]
    need(plan["footprint"]==FOOT and can["uf2SHA256"]==UF2,"unexpected independent footprint")
    f=json.loads(pin(B/"bench-fallback-receipt-v1.json",
        "645f1f3abd0c286920fa7b14214d3cfb9dc075073c106a95e90c4afde02c9970"))
    manifest=json.loads(pin(B/"build-manifest.json",can["manifestSHA256"]))
    need(manifest["artifacts"]["uf2"]["sha256"]==UF2==f["verified"]["uf2"]["decoded_sha256"] and
         f["build_manifest"]["sha256"]==can["manifestSHA256"] and manifest["build"]==can["build"],
         "Builder manifest/fallback crosslink mismatch")
    d=pin(B/"linked-device-config.bin",can["descriptorSHA256"])
    need(d.hex()==plan["descriptorHex"] and len(d)==145,"wrong linked descriptor")
    encoded=pin(B/"mm_pcm1g_capture.uf2.b64",
                "e17ed6dce8bd70ef72c58673f33042a0e77d10ecd8435b81bd581f38f38a6f02")
    uf2=base64.b64decode(b"".join(encoded.split()),validate=True)
    need(len(uf2)==73216 and sha(uf2)==UF2,"missing/corrupt exact private UF2")
    chunks=[]
    for i in range(143):
        b=uf2[i*512:(i+1)*512]
        need(struct.unpack_from("<8I",b)==(0x0a324655,0x9e5d5157,0x2000,0x10000000+256*i,256,i,143,0xe48bff56)
             and struct.unpack_from("<I",b,508)==(0x0ab16f30,),f"bad UF2 block {i}")
        chunks.append(b[32:288])
    body=b"".join(chunks)
    need(len(body)==FOOT["verifyBytes"] and sha(body)==plan["payloadSHA256"] and
         body[0x78a4:0x78a4+18]+body[0x7824:0x7824+127]==d and
         sha(body+bytes(256))==plan["predictedStockProgramSHA256"],"wrong selected addressed range/body")
    m["PROFILE"]=plan["profile"]
    prior=json.loads(pin(H/"T067-boot-continuation-native/verified-boot.json",PRIOR))["binding"]
    return m,plan,uf2,prior
def snap_stable(snapshot,p):
    x,y=snapshot(p),snapshot(p)
    need(x==y,f"{p} drift within passive bracket")
    return x
def zero(m,prior):
    z=snap_stable(m["identity_snapshot"],"3-2")
    need(z==prior["zero"],"Zero guard mismatch")
    return z
def old(m,prior):
    y=snap_stable(m["identity_snapshot"],"3-1")
    need(y==prior["yd"],"not exact held T067 inert 003:070")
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
    need(pin(work/"candidate.uf2",UF2)==uf2,"UF2 scratch copy mismatch before target action")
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
def audio_binding(work,y,z,version):
    # No character-device opens; exact projected interface ownership, not a claim.
    seen={}
    parent=Path(y["path"])
    for n,sub in ((0,"01"),(1,"02")):
        name=f"3-1:1.{n}"
        p=(parent/name).resolve(strict=True)
        need(p.parent==parent and p.name==name,"wrong audio interface projection")
        fields={k:(p/k).read_text().rstrip("\n") for k in
                ("bInterfaceNumber","bInterfaceClass","bInterfaceSubClass","bInterfaceProtocol","bAlternateSetting")}
        need(tuple(fields[k] for k in ("bInterfaceNumber","bInterfaceClass","bInterfaceSubClass","bInterfaceProtocol"))==
             (f"{n:02x}","01",sub,"20"),"wrong AC/AS class projection")
        d=p/"driver"
        try:
            t=d.lstat()
        except FileNotFoundError:
            drv=dict(state="not-listed")
        else:
            need(d.is_symlink(),"not a driver symlink")
            target=d.readlink()
            try:
                resolved=d.resolve(strict=True)
            except FileNotFoundError:
                drv=dict(state="unresolved-link",link=str(target))
            else:
                drv=dict(state="bound",link=str(target),path=str(resolved),name=resolved.name)
        s=p/"interface"
        try:
            text=s.read_bytes()
        except FileNotFoundError:
            text=None
        if n==1 and text is not None: need(text.rstrip(b"\n")==b"Mono S16 capture","wrong cached AS string")
        if n==0: need(text is None,"unexpected AC0 interface string")
        seen[str(n)]=dict(path=str(p),fields=fields,driver=drv,
                          cachedStringHex=None if text is None else text.hex(),interfaceInode=p.stat().st_ino)
    save(work/f"audio-binding-{version}.json",dict(interfaces=seen,yd=y,zero=z,
        stringsScope="sysfs cached device strings; AS if projected; raw IAD/LANGID not acquired"))
    return seen

def boot(m,plan,prior,work,gate,primary_hash):
    q=json.loads(pin(A/"writer-pass.json",gate))
    need(q["candidate"]==plan["candidate"] and q["footprint"]==FOOT and q["writer"]["clean"] is True,
         "wrong accepted writer checkpoint")
    primary=json.loads(pin(A/"bench-shell-primary.json",primary_hash))
    need(type(primary["exit_code"]) is int and primary["exit_code"]==0 and
         primary["timed_out"] is False and primary["truncated"] is False,"unclean primary writer status")
    events=[json.loads(line) for line in primary["output"].splitlines() if line.startswith("{")]
    ends=[x for x in events if x["kind"]=="verified-load-only"]
    w=pin(A/"picotool-load-raw.log",q["writer"]["rawSHA256"])
    need(check_writer(w)==q["writerSummary"] and len(ends)==1 and
         ends[0]["checkpointSHA256"]==gate and ends[0]["writerSHA256"]==q["writer"]["rawSHA256"],
         "primary writer or raw summary mismatch")
    cmd=[x["argv"] for x in events if x["kind"]=="command" and len(x["argv"])>1 and x["argv"][1]=="load"]
    addr=q["romBinding"]["yd"]["fields"]["devnum"]
    need(len(cmd)==1 and Path(cmd[0][0]).name=="picotool" and
         cmd[0][1:]==["load","-v","candidate.uf2","--bus","3","--address",addr,"--vid","0x2e8a"],
         "wrong original selected stock writer")
    same=rom(m,prior,work,q["romBinding"])
    save(work/"before-reset-rom.json",same)
    event("phase",mode="separate-normal-boot",writerSHA256=q["writer"]["rawSHA256"],writerPrimarySHA256=primary_hash)
    ocd(work,work/"openocd-reset-run.log","boot")
    y=await_fresh(work/"boot-samples.jsonl",m,prior,same["yd"],"app")
    need(y["descriptorHex"]==plan["descriptorHex"] and y["fields"]["manufacturer"]=="MiniMIDI",
         "wrong actual 145-byte T075 descriptor or manufacturer")
    z=zero(m,prior)
    need(z==same["zero"] and y==snap_stable(m["identity_snapshot"],"3-1"),"fresh app/probe became unstable")
    a=audio_binding(work,y,z,"first")
    b=audio_binding(work,y,z,"final")
    need(z==zero(m,prior) and y==snap_stable(m["identity_snapshot"],"3-1"),"app/probe drift across audio snapshots")
    binding=dict(yd=y,zero=z)
    d=dict(schema="T075-boot-observed-v1",candidate=plan["candidate"],footprint=FOOT,
           writer=dict(**q["writer"],primarySHA256=primary_hash),
           reset=dict(clean=True,rawSHA256=sha((work/"openocd-reset-run.log").read_bytes())),
           rom=dict(devnum=int(same["yd"]["fields"]["devnum"]),sysInode=same["yd"]["sysInode"]),
           binding=binding)
    save(work/"boot-observed.json",d)
    event("fresh-boot-only",address=y["fields"]["devnum"],identity=binding,observerInvoked=False,
          audioOwnerFirst={k:v["driver"] for k,v in a.items()},audioOwnerFinal={k:v["driver"] for k,v in b.items()},
          bootObservedSHA256=sha((work/"boot-observed.json").read_bytes()))
def main():
    args=sys.argv[1:]
    m,p,u,prior=read_audit()
    if args==["--audit-only"]:
        event("file-only",candidate=p["candidate"],footprint=FOOT); return
    need(args==["--load-only"] or len(args)==3 and args[0]=="--boot-only","wrong exact authorized stage")
    work=A if args[0]=="--load-only" else D
    work.mkdir(mode=0o700)
    event("phase" if args[0]=="--load-only" else "boot-wrapper",mode=args[0],sourceSHA256=sha(Path(__file__).read_bytes()),candidate=p["candidate"],footprint=FOOT)
    if args[0]=="--load-only": load(m,p,u,prior,work)
    else: boot(m,p,prior,work,args[1],args[2])
if __name__=="__main__":
    try: main()
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        event("stop",error=f"{type(e).__name__}: {e}")
        sys.exit(1)
