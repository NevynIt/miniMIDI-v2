#!/usr/bin/env python3
"""One T113 samples-only path. No epoch reads, PCM probing, recovery or alternate backend."""
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import signal
import struct
import subprocess
import sys
import time

H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
BU=H.parent/"builder"
LD=H/"T113-load-native"
BT=H/"T113-boot-native"
CP=H/"T113-samples-native"
UF2="ee288a58c30b7f592a41cf6f3fcf8f31eae3a16f4d84cc25b6b51bcb6ea4d0b1"
PKG="0fa63a91d2e13714937777dca57c463e9a1276b8b3b5de1f9639e1bdf0fe7355"
ELF="b7aa538c24ba710db7b692c814048a6a1d6bbf2a1692a15ae26750d893e81aa4"
DES="952407a721ad7e023ae2f0bf92f84599d620e228cbb1cdd6532efaf33e2d6f3c"
OLD="d454ab3895cd789759fed02fb0d68fdc96f3807984f09bdfd84c8a2cbaa8014d"
CAND=dict(build="T088-f908893a",uf2SHA256=UF2,packageSHA256=PKG,elfSHA256=ELF,descriptorSHA256=DES)
FOOT=dict(start=0x10000000,verifyEnd=0x10008500,verifyBytes=34048,writeEnd=0x10009000,sectors=9,unverifiedZeroTailBytes=2816)
PROFILE=dict(vid="cafe",pid="4009",product="MiniMIDI V2 PCM IN YD p1d2",serial="5044187858B16B0C")
FLAGS=("-N","--fatal-errors","--disable-resample","-v","-t","raw","-c","1","-f","S16_LE","-r","48000","-s","3072")

def need(x,e):
    if not x: raise ValueError(e)
def sha(x): return hashlib.sha256(x).hexdigest()
def pin(p,s):
    b=p.read_bytes()
    need(sha(b)==s,f"wrong fixed SHA256: {p}")
    return b
def unpack(f,s):
    ns=dict(__name__="t113_components_only",__file__=str(f))
    exec(compile(pin(f,s),str(f),"exec"),ns)
    return ns
def nsus(): return time.monotonic_ns()//1000

def audit():
    b=BU/"T089-f908893a"
    q=json.loads(pin(b/"package.json",PKG))
    need(q["canonical"]["elf_sha256"]==ELF and q["canonical"]["linked_descriptor_sha256"]==DES,
         "wrong exact p1d2 package")
    elf=json.loads(pin(BU/"T088-f908893a"/"elf-identity.json",
                      "b19e848db38aa48b22d02c56f75c199c467801c60640c284b19b419ecb589da7"))
    u=pin(b/"pcm1d_probe.uf2",UF2)
    need(len(u)==133*512,"wrong UF2 length")
    parts=[]
    for i in range(133):
        row=u[i*512:(i+1)*512]
        need(struct.unpack_from("<8I",row)==(0x0a324655,0x9e5d5157,0x2000,0x10000000+i*256,256,i,133,0xe48bff56)
             and not any(row[288:508]) and row[508:]==bytes.fromhex("306fb10a"),f"wrong addressed UF2 record {i}")
        parts.append(row[32:288])
    p=b"".join(parts)
    need(len(p)==34048 and p[0x843c:]==bytes(196)
         and sha(p)=="a83052c074a5a0e7f9b6ebbaf06f84ba2ccd53bfbbdd041b6806282fc667fae0"
         and sha(p+bytes(2816))=="57efcbd973f2dde80eb17b90eff5f26f11887562c1abaed02097ca3dbc6e548e",
         "wrong stock verify/write footprint")
    desc=p[0x6f64:0x6f64+18]+p[0x6ee4:0x6ee4+127]
    e=elf["linked_descriptors"]
    need(len(desc)==145 and sha(desc)==DES and desc.hex()==e["device_hex"]+e["configuration_hex"]
         and desc[12:14]==bytes.fromhex("0403") and struct.unpack_from("<I",p,0x303c)==(0x10006f94,)
         and p[0x6f94:0x6f9d]==b"MiniMIDI\0","wrong exact linked descriptor/manufacturer")
    old=json.loads(pin(H/"T112-traffic-native"/"identity-after.json",OLD))
    prior=old["binding"]
    ops=unpack(H/"t076-load-boot.py","e40b374f96b59ec5f6ef93bc2de1a34bc688b555de0d1048a379b1b215071aa8")
    def incumbent(m,prior):
        now=ops["snap_stable"](m["identity_snapshot"],"3-1")
        need(now==prior["yd"],"not exact held b1v1 003:074")
        return now
    ops.update(UF2=UF2,OLD_ADDR="74",FOOT=FOOT,old=incumbent)
    m=unpack(H/"t064-collect-t066-v2.py",ops["COLLECTOR"])
    m["PROFILE"]=PROFILE
    one=unpack(H/"t109-boot1.py","d4186b1ac61d88cae565b39cf95cdfc8ea2d3020f3d98cc95bf3e4e60cb6bf88")
    # Only use the two existing read-only host-proof components.
    # Neither v3 launcher nor any MEM-AP/active epoch/ALSA-software custody phase is invoked.
    cfg=unpack(H/"t091-guard-v3.py","fe7199db4df507ed7b420fd7d76e3c7c97211637792072e6081b4f2c8964fa8f")["CHomeConfig"]
    passive=unpack(H/"t091-p1d2-v3.py","c21d8ed0ad604ba67314b25eda28dc0a437517e25d8da5a293a5a132759fe9ca")
    return ops,m,one["primary"],cfg,passive["pcm_mapping"],passive["no_legacy_aload"],prior,u,desc

def config(cfg):
    lib=C.CDLL("libasound.so.2")
    for name,val in (("snd_config_topdir",b"/usr/share/alsa"),("snd_asoundlib_version",b"1.2.8")):
        f=getattr(lib,name)
        f.argtypes=[]; f.restype=C.c_char_p
        need(f()==val,f"wrong stock runtime {name}")
    return json.loads(json.dumps(cfg(lib).inspect()))

def load(ops,m,cfg,prior,u):
    before=dict(yd=ops["old"](m,prior),zero=ops["zero"](m,prior))
    ops["save"](LD/"held-b1v1-before.json",before)
    a=shutil.which("arecord")
    need(a is not None and Path(a).is_absolute() and Path(a).name=="arecord","stock arecord not visible")
    digest=sha(Path(a).read_bytes())
    version=ops["run"](LD,LD/"arecord-version.log",[a,"--version"],timeout=3).decode("ascii")
    need(re.search(r"^arecord:\s+version\s+1\.2\.8\b",version,re.M) is not None,"unexpected arecord version")
    helptext=ops["run"](LD,LD/"arecord-help.log",[a,"--help"],timeout=3).decode("ascii")
    need(all(re.search(r"(?<![\w-])"+re.escape(flag)+r"(?![\w-])",helptext) for flag in
             ("-D","-N","--fatal-errors","--disable-resample","-v","-t","-c","-f","-r","-s")) and
         "S16_LE" in helptext,"required stock arecord options absent")
    g=config(cfg)
    need(config(cfg)==g and sha(Path(a).read_bytes())==digest and before==dict(yd=ops["old"](m,prior),zero=ops["zero"](m,prior)),
         "changed preflight before target stage")
    ops["save"](LD/"host-preflight.json",dict(arecord=a,binarySHA256=digest,flags=FLAGS,config=g,
                versionSHA256=sha(version.encode()),helpSHA256=sha(helptext.encode())))
    ops["event"]("host-preflight-closed",arecord=a,binarySHA256=digest,noSoundOpen=True,binding=before,
                 preflightSHA256=sha((LD/"host-preflight.json").read_bytes()))
    ops["load"](m,dict(candidate=CAND),u,prior,LD)

def boot(ops,m,primary,prior,desc,gate,load_primary):
    q=json.loads(pin(LD/"writer-pass.json",gate))
    end,events=primary(LD/"bench-shell-primary.json",load_primary,"verified-load-only")
    raw=pin(LD/"picotool-load-raw.log",q["writer"]["rawSHA256"])
    need(q["candidate"]==CAND and q["footprint"]==FOOT and q["writer"]["clean"] is True and
         end["checkpointSHA256"]==gate and end["writerSHA256"]==sha(raw) and ops["check_writer"](raw)==q["writerSummary"],
         "wrong accepted writer gate")
    a=q["romBinding"]["yd"]["fields"]["devnum"]
    cmds=[r["argv"] for r in events if r["kind"]=="command" and r["argv"][1:3]==["load","-v"]]
    need(len(cmds)==1 and Path(cmds[0][0]).name=="picotool" and
         cmds[0][1:]==["load","-v","candidate.uf2","--bus","3","--address",a,"--vid","0x2e8a"],
         "wrong exact writer arguments")
    pre=[r for r in events if r["kind"]=="host-preflight-closed"]
    need(len(pre)==1,"missing pre-change arecord/config proof")
    pin(LD/"host-preflight.json",pre[0]["preflightSHA256"])
    same=ops["rom"](m,prior,BT,q["romBinding"])
    ops["save"](BT/"before-reset-rom.json",same)
    ops["ocd"](BT,BT/"openocd-reset-run.log","boot")
    y=ops["await_fresh"](BT/"boot-samples.jsonl",m,prior,same["yd"],"app")
    need(y["descriptorHex"]==desc.hex() and y["fields"]["manufacturer"]=="MiniMIDI"
         and y==ops["snap_stable"](m["identity_snapshot"],"3-1") and same["zero"]==ops["zero"](m,prior),
         "wrong or drifting p1d2/Zero")
    d=dict(candidate=CAND,binding=dict(yd=y,zero=same["zero"]),footprint=FOOT,
           loadPrimarySHA256=load_primary,preflightSHA256=pre[0]["preflightSHA256"],
           resetRawSHA256=sha((BT/"openocd-reset-run.log").read_bytes()))
    ops["save"](BT/"boot-observed.json",d)
    ops["event"]("p1d2-fresh-configured",bootSHA256=sha((BT/"boot-observed.json").read_bytes()),binding=d["binding"])

def actual_setup(raw,mapping):
    s=raw.decode("utf8","strict")
    need(not re.search(r"xrun|overrun|underrun|warning|error|failed|unable|busy|cannot|interrupted",s,re.I),
         "unexpected diagnostic/XRUN (see raw verbose/stderr)")
    got=re.findall(r"^Hardware PCM card\s+(\d+)\s+'.*?'\s+device\s+(\d+)\s+subdevice\s+(\d+)\s*$",s,re.M)
    need(len(got)==1 and tuple(map(int,got[0]))==tuple(mapping[k] for k in ("card","device","subdevice")),
         "one actual hardware PCM tuple not proven by verbose dump")
    for k,v in (("stream","CAPTURE"),("format","S16_LE"),("channels","1"),("rate","48000")):
        current=re.findall(r"^\s*"+k+r"\s*:\s*([^\r\n]+)$",s,re.M)
        need([x.strip() for x in current]==[v],f"actual negotiated {k} mismatch/missing: {current}")
    return dict(type="hw",card=mapping["card"],device=mapping["device"],subdevice=mapping["subdevice"],
                stream="CAPTURE",format="S16_LE",channels=1,rate=48000)

def sample(raw):
    need(len(raw)==6144,f"expected exactly 6144 sample bytes; got {len(raw)}")
    a=struct.unpack("<3072H",raw)
    band=a[0]&0xf000
    need(band in (0x8000,0x1000),f"starting high nibble outside T111: {band:#06x}")
    start=a[0]&0xfff
    for i,w in enumerate(a):
        want=band|((start+i)&0xfff)
        need(w==want,f"sample first mismatch at {i}: got {w:#06x}, expected {want:#06x}")
    return dict(frames=len(a),bytes=len(raw),band=hex(band),firstLow12=start,lastLow12=a[-1]&0xfff,sampleSHA256=sha(raw))

def capture(ops,m,primary,cfg,map_pcm,no_legacy,prior,desc,gate,boot_primary):
    q=json.loads(pin(BT/"boot-observed.json",gate))
    r,_=primary(BT/"bench-shell-primary.json",boot_primary,"p1d2-fresh-configured")
    need(r["bootSHA256"]==gate and r["binding"]==q["binding"] and q["candidate"]==CAND and
         q["footprint"]==FOOT,"wrong exact p1d2 boot handoff")
    pin(BT/"openocd-reset-run.log",q["resetRawSHA256"])
    f=json.loads(pin(LD/"host-preflight.json",q["preflightSHA256"]))
    a=f["arecord"]
    need(Path(a).is_absolute() and Path(a).name=="arecord" and list(FLAGS)==f["flags"] and
         sha(Path(a).read_bytes())==f["binarySHA256"],"arecord changed after preflight")
    want=q["binding"]
    def snap():
        y=ops["snap_stable"](m["identity_snapshot"],"3-1"); z=ops["zero"](m,prior)
        need(dict(yd=y,zero=z)==want and y["descriptorHex"]==desc.hex(),"p1d2/Zero generation drift")
        return dict(yd=y,zero=z,mapping=map_pcm(y,0))
    now=snap()
    g=config(cfg)
    need(g==f["config"] and config(cfg)==g and snap()==now,"changed stock config/USB/driver/ALSA binding")
    card,dev,sub=(now["mapping"][k] for k in ("card","device","subdevice"))
    legacy=no_legacy(card)
    ops["save"](CP/"pre-open.json",dict(binding=now,config=g,legacy=legacy,argv0=a))
    hw=f"hw:{card},{dev},{sub}"
    output=CP/"samples.raw"
    log,err=CP/"arecord.stdout",CP/"arecord.stderr"
    cmd=[a,"-D",hw,*FLAGS,str(output)]
    rc=None; timeout=False; kill_error=None
    with log.open("xb") as o,err.open("xb") as e:
        begin=nsus()
        deadline=begin+3_000_000
        ops["event"]("one-arecord",argv=cmd,startUs=begin,deadlineUs=deadline,legacy=legacy)
        proc=subprocess.Popen(cmd,cwd=CP,stdout=o,stderr=e,stdin=subprocess.DEVNULL,start_new_session=True)
        try:
            rc=proc.wait(timeout=max(0,(deadline-nsus())/1e6))
        except subprocess.TimeoutExpired:
            timeout=True
            try: os.killpg(proc.pid,signal.SIGKILL)
            except OSError as ex: kill_error=str(ex)
            try: rc=proc.wait(timeout=.1)
            except subprocess.TimeoutExpired: pass
        end=nsus()
    d=dict(rc=rc,timeout=timeout or end>=deadline,startUs=begin,endUs=end,killError=kill_error,
           normalExitObserved=rc==0 and not timeout and end<deadline,
           cleanupUnproven=timeout or end>=deadline or rc!=0,outputExists=output.exists(),
           outputBytes=output.stat().st_size if output.exists() else None)
    ops["save"](CP/"arecord-status.json",d); ops["event"]("arecord-return",**d)
    need(d["normalExitObserved"],"capture error or observation deadline; keep actual receipt, do not diagnose from timeout")
    require_stats=actual_setup(err.read_bytes()+b"\n"+log.read_bytes(),now["mapping"])
    need(d["outputBytes"]==6144,f"wrong/short original raw byte count: {d['outputBytes']}")
    samples=sample(output.read_bytes())
    after=snap()
    ops["save"](CP/"post-close.json",after)
    need(after==now,"p1d2/Zero/mapping drift across one capture")
    report=dict(actual=require_stats,samples=samples,scope="ALSA driver sample delivery only",
                lifecycleQualified=False,retirementTested=False,epochWitnessed=False)
    ops["save"](CP/"samples-only-result.json",report)
    ops["event"]("p1d2-ALSA-samples-only",**report)

def main(args):
    ops,m,primary,cfg,pcm,legacy,prior,u,desc=audit()
    if args==["--audit-only"]:
        ops["event"]("offline-file-only",candidate=CAND,footprint=FOOT,flags=FLAGS); return
    need(args==["--load-only"] or len(args)==3 and args[0] in ("--boot-only","--capture-only"),"wrong exact phase")
    os.environ["LC_ALL"]="C"
    work={"--load-only":LD,"--boot-only":BT,"--capture-only":CP}[args[0]]
    work.mkdir(mode=0o700)
    ops["event"]("scope",mode=args[0],sourceSHA256=sha(Path(__file__).read_bytes()),candidate=CAND,footprint=FOOT)
    if args[0] in ("--load-only","--boot-only"):
        for p,h in {**m["STOCK"],"/usr/share/openocd/scripts/target/rp2040.cfg":
                    "3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346"}.items():
            pin(Path(p),h)
    if args[0]=="--load-only": load(ops,m,cfg,prior,u)
    elif args[0]=="--boot-only": boot(ops,m,primary,prior,desc,*args[1:])
    else: capture(ops,m,primary,cfg,pcm,legacy,prior,desc,*args[1:])

if __name__=="__main__":
    try: main(sys.argv[1:])
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        print(json.dumps(dict(kind="stop",error=f"{type(e).__name__}: {e}",retry=False)),flush=True)
        sys.exit(1)
