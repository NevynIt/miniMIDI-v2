#!/usr/bin/env python3
"""Boot1-only adapter to T076 verified-load primitives and the unmodified T007 exchange."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
BUILDER=H.parent/"builder"
LD=H/"T109-load-native"
BT=H/"T109-boot-native"
TR=H/"T109-traffic-native"
UF2="2a4996f3c997af57d5485986202a66bffb09870ae4cfc55bb17e6a1a40d106f8"
PKG="979caed6a462c7d119ed30a758687b9c663aee307ae94a680b6301bcee10e2f0"
DID="0e7544d42699d953c2e530637647f43946457f7086b7a7675e9efa8ab52e2e98"
ELF="b5349a658e532de966fff9d4936d9d35e5f4b35c0caea23922f906d8d94259a5"
COL="05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9"
FOOT=dict(start=0x10000000,verifyEnd=0x10006800,verifyBytes=26624,writeEnd=0x10007000,
          sectors=7,unverifiedZeroTailBytes=2048)
PROFILE=dict(path="3-1",vid="cafe",pid="4009",serial="5044187858B16B0C",
             product="MiniMIDI V2 Boot1 YD b1v1",bcdDevice="0501",config=1)
CAND=dict(build="T106-8b9af75807a4",uf2SHA256=UF2,packageSHA256=PKG,elfSHA256=ELF,descriptorSHA256=DID)

def need(x,e):
    if not x: raise ValueError(e)
def sha(b): return hashlib.sha256(b).hexdigest()
def pin(p,s):
    b=p.read_bytes()
    need(sha(b)==s,f"wrong fixed SHA256: {p}")
    return b
def mod(p,s):
    g=dict(__name__="t109_pinned_module",__file__=str(p))
    exec(compile(pin(p,s),str(p),"exec"),g)
    return g

def audit():
    b=BUILDER/"T108-8b9af75807a4"
    a=json.loads(pin(b/"package.json",PKG))
    config=json.loads(pin(BUILDER/"T107-8b9af75807a4"/"identity-budget.json",
                          "70fe334f427857dd9ec78d839d09d72ed8c75b9ad4dd272b33808e3f4cb75ed3"))["linked_usb"]
    c=a["canonical"]
    need(c["source_id_sha256"].startswith("8b9af75807a4") and c["elf_sha256"]==ELF
         and c["linked_descriptor_sha256"]==DID and c["product"]==PROFILE["product"],"wrong package lineage")
    u=pin(b/"mm_boot1_yd.uf2",UF2)
    need(len(u)==104*512,"wrong UF2 length")
    parts=[]
    for i in range(104):
        v=u[512*i:512*(i+1)]
        need(struct.unpack_from("<8I",v)==(0x0a324655,0x9e5d5157,0x2000,0x10000000+256*i,256,i,104,0xe48bff56)
             and not any(v[288:508]) and v[508:]==bytes.fromhex("306fb10a"),f"wrong addressed UF2 record {i}")
        parts.append(v[32:288])
    p=b"".join(parts)
    need(sha(p)=="ebd5110c3ded613da9376ca397335797173d6401813f7cf217fb084b2c240a4b"
         and len(p)==FOOT["verifyBytes"] and p[0x67a0:]==bytes(96)
         and sha(p+bytes(2048))=="dd06dd0e381f1d275bdaa6d0b5fab109dc5d39c4366177e69e980257885ee3e4",
         "unexpected payload/expected stock footprint")
    desc=p[0x55dc:0x55dc+18]+p[0x5534:0x5534+167]
    need(len(desc)==185 and sha(desc)==DID and desc[12:14]==bytes.fromhex("0105")
         and desc.hex()==config["device_hex"]+config["config_hex"]
         and sha(desc[18:])=="08f6e6a5dd6c282f653a70e15d1444fc86973ee318ccb4e0cae41f193e9b84a6",
         "wrong linked descriptor or configuration")
    ops=mod(H/"t076-load-boot.py","e40b374f96b59ec5f6ef93bc2de1a34bc688b555de0d1048a379b1b215071aa8")
    # Use only shared T076 primitives, not its T075-specific audit or boot/ALSA branch.
    def old(m,prior):
        now=ops["snap_stable"](m["identity_snapshot"],"3-1")
        need(now==prior["yd"],"not the exact held T076 p1g1")
        return now
    ops.update(UF2=UF2,FOOT=FOOT,OLD_ADDR="72",A=LD,D=BT,old=old)
    m=mod(H/"t064-collect-t066-v2.py",ops["COLLECTOR"])
    m["PROFILE"]=PROFILE
    prior=json.loads(pin(H/"T076-boot-native"/"boot-observed.json",
                     "0f33096ec355004eb26a6c0c4ebe7a35cab377a5928d69847acb0f769d551f47"))["binding"]
    return ops,m,prior,u,desc

def plan(y):
    g=dict(PROFILE,bus=3,address=int(y["fields"]["devnum"]))
    return dict(candidate=dict(build=CAND["build"],uf2Sha256=UF2),profile=PROFILE,generation=g,
                maxGapUs=2100000,quietUs=250000,timeoutUs=2000000,
                refs=dict(buildLoad=str(LD/"writer-pass.json")+" + "+str(BT/"boot-observed.json"),
                          descriptors=str(BT/"boot-observed.json")+"#binding + actual cached interface strings",
                          bindings="capture.jsonl#bindings{Before,After}",rawIO="capture.jsonl#io",
                          lifecycle="T020 unqualified; traffic only, no positive control"))

def primary(p,h,terminal):
    doc=json.loads(pin(p,h))
    need(type(doc["exit_code"]) is int and doc["exit_code"]==0 and doc["timed_out"] is doc["truncated"] is False,
         "unclean original runner status")
    events=[json.loads(line) for line in doc["output"].splitlines() if line.startswith("{")]
    done=[e for e in events if e["kind"]==terminal]
    need(len(done)==1 and events[-1]==done[0],"missing one original final checkpoint")
    return done[0],events

def app(m,ops,prior,expected,desc):
    y=ops["snap_stable"](m["identity_snapshot"],"3-1")
    z=ops["zero"](m,prior)
    need(y==expected and y["descriptorHex"]==desc.hex() and y["fields"]["manufacturer"]=="MiniMIDI",
         "fresh app binding, full linked descriptor or manufacturer mismatch")
    strings={}
    for i,value in ((0,"Diagnostics"),(2,"Music")):
        par=Path(y["path"])
        q=par/f"3-1:1.{i}"
        need(q.resolve(strict=True)==q,"wrong string-interface ancestry")
        b=(q/"interface").read_bytes()
        need(b.rstrip(b"\n")==value.encode(),"wrong actual cached CDC/MIDI interface string")
        strings[str(i)]=dict(source=str(q/"interface"),rawHex=b.hex(),value=value)
    need(y==ops["snap_stable"](m["identity_snapshot"],"3-1") and z==ops["zero"](m,prior),
         "app/probe changed across actual string reads")
    return dict(yd=y,zero=z),strings

def boot(m,ops,prior,desc,gate,load_sha):
    q=json.loads(pin(LD/"writer-pass.json",gate))
    need(q["candidate"]==CAND and q["footprint"]==FOOT and q["writer"]["clean"] is True,
         "wrong Boot1 writer checkpoint")
    end,events=primary(LD/"bench-shell-primary.json",load_sha,"verified-load-only")
    raw=pin(LD/"picotool-load-raw.log",q["writer"]["rawSHA256"])
    need(end["checkpointSHA256"]==gate and end["writerSHA256"]==sha(raw)
         and ops["check_writer"](raw)==q["writerSummary"],"writer primary/raw summary mismatch")
    cmds=[e["argv"] for e in events if e["kind"]=="command" and e["argv"][1:3]==["load","-v"]]
    addr=q["romBinding"]["yd"]["fields"]["devnum"]
    need(len(cmds)==1 and Path(cmds[0][0]).name=="picotool" and
         cmds[0][1:]==["load","-v","candidate.uf2","--bus","3","--address",addr,"--vid","0x2e8a"],
         "wrong original selected stock writer argv")
    same=ops["rom"](m,prior,BT,q["romBinding"])
    ops["save"](BT/"before-reset-rom.json",same)
    ops["ocd"](BT,BT/"openocd-reset-run.log","boot")
    y=ops["await_fresh"](BT/"boot-samples.jsonl",m,prior,same["yd"],"app")
    binding,strings=app(m,ops,prior,y,desc)
    out=dict(schema="T109-boot-observed-v1",candidate=CAND,footprint=FOOT,binding=binding,
             strings=strings,writerPrimarySHA256=load_sha,writerSHA256=sha(raw),rom=same["yd"],
             resetRawSHA256=sha((BT/"openocd-reset-run.log").read_bytes()))
    ops["save"](BT/"boot-observed.json",out)
    ops["event"]("boot1-fresh-configured",bootObservedSHA256=sha((BT/"boot-observed.json").read_bytes()),
                 binding=binding,strings=strings)

def capture(m,ops,prior,desc,boot_sha,boot_primary_sha):
    q=json.loads(pin(BT/"boot-observed.json",boot_sha))
    end,_=primary(BT/"bench-shell-primary.json",boot_primary_sha,"boot1-fresh-configured")
    need(q["schema"]=="T109-boot-observed-v1" and q["candidate"]==CAND and q["footprint"]==FOOT
         and end["bootObservedSHA256"]==boot_sha and q["binding"]==end["binding"],"wrong accepted normal-boot receipt")
    pin(BT/"openocd-reset-run.log",q["resetRawSHA256"])
    bind,strings=app(m,ops,prior,q["binding"]["yd"],desc)
    need(bind==q["binding"] and strings==q["strings"],"identity changed since boot")
    col=TR/"collector.py"
    col.write_bytes(pin(H/"t007-acquire.py",COL))
    pin(col,COL)
    inp=TR/"acquisition.json"
    ops["save"](inp,plan(bind["yd"]))
    with (TR/"capture.jsonl").open("xb") as o,(TR/"capture.stderr").open("xb") as e:
        r=subprocess.run([sys.executable,"-I","-B","-u",str(col),"acquire",str(inp)],
                         cwd=TR,stdout=o,stderr=e,timeout=24,check=False)
    ops["event"]("collector-return",rc=r.returncode,stdoutSHA256=sha((TR/"capture.jsonl").read_bytes()),
                 stderrSHA256=sha((TR/"capture.stderr").read_bytes()))
    after,names=app(m,ops,prior,bind["yd"],desc)
    need(after==bind and names==strings,"post-capture identity drift")
    rows=[json.loads(l) for l in (TR/"capture.jsonl").read_text().splitlines()]
    need(r.returncode==1 and not (TR/"capture.stderr").stat().st_size and
         len(rows)==2 and [e["kind"] for e in rows]==["plan","receipt"],"incomplete T007 capture")
    receipt=rows[1]; ev=receipt["evidence"]; c=ev["capture"]
    joined=receipt["completeTransport"] is True and len(ev["events"])==18 and not c["residual"] and not c["usbEvents"]
    need(joined and c["errors"]==["missing USB uevent delivery control"] and
         all(receipt["quietWindows"][k]["state"]=="complete" for k in ("initial","final")),
         "T007 transfer/quiet/binding mismatch (review original first stop)")
    for f,obj in (("plan.json",rows[0]["plan"]),("evidence.json",ev)):
        ops["save"](TR/f,obj)
    ops["event"]("boot1-traffic-only",transferFrames=18,lifecycleQualified=False,probeUnchanged=True)

def main(args):
    ops,m,prior,u,desc=audit()
    if args==["--audit-only"]:
        col=mod(H/"t007-acquire.py",COL)
        p=col["new_plan"](plan(dict(fields=dict(devnum="99"))))
        need(p["protocol"]=="T006-QS" and len(p["steps"])==4 and len(p["nonces"])==5,
             "existing collector failed proposed profile")
        ops["event"]("offline-only",candidate=CAND,footprint=FOOT,collectorSHA256=COL,nativeRan=False)
        return
    need(args==["--load-only"] or len(args)==3 and args[0] in ("--boot-only","--capture-only"),
         "only file audit or one separately released stage")
    os.environ["LC_ALL"]="C"
    work={"--load-only":LD,"--boot-only":BT,"--capture-only":TR}[args[0]]
    work.mkdir(mode=0o700)
    ops["event"]("phase",mode=args[0],candidate=CAND,sourceSHA256=sha(Path(__file__).read_bytes()))
    if args[0] in ("--load-only","--boot-only"):
        for p,h in {**m["STOCK"],"/usr/share/openocd/scripts/target/rp2040.cfg":
                    "3c9e44e0bc0e1eea6ace5f3ecf31c34e2918025d7820f09f95f087a2ae5d5346"}.items():
            pin(Path(p),h)
    if args[0]=="--load-only":
        pin(H/"t007-acquire.py",COL)
        ops["load"](m,dict(candidate=CAND),u,prior,LD)
    elif args[0]=="--boot-only": boot(m,ops,prior,desc,*args[1:])
    else: capture(m,ops,prior,desc,*args[1:])

if __name__=="__main__":
    try: main(sys.argv[1:])
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        print(json.dumps(dict(kind="stop",error=f"{type(e).__name__}: {e}",retry=False)),flush=True)
        sys.exit(1)
