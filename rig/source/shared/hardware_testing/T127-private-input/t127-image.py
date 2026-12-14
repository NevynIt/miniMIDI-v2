#!/usr/bin/env python3
"""T127 exact held p1d2 -> exact verified T075, no named owner dispatch here."""
import base64,hashlib,json,os,subprocess,sys
from pathlib import Path
H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
D=H/"T127-private-input"
A=H/"T127-load-native"
B=H/"T127-boot-native"
ELF="11c81db1d227c648ba5ca6fd01d65c0a56f9eecefbf70ae51dd99c08e74c8d6f"
UF2="85d1f2a994702d7236d372734176017aec6e10e3f0c3e5b84b9e90452ab73a63"
LAU="1b4a9f90641f7297db19618b353a82e103a3099441e45f1d58cc234ad572daec"
def need(ok,e):
    if not ok: raise ValueError(e)
def sha(x): return hashlib.sha256(x).hexdigest()
def pin(p,s):
    b=p.read_bytes()
    need(sha(b)==s,f"wrong fixed SHA256: {p}")
    return b
def inputs():
    path=H/"t076-load-boot.py"
    source=pin(path,"e40b374f96b59ec5f6ef93bc2de1a34bc688b555de0d1048a379b1b215071aa8")
    n=dict(__name__="t127_exact_t076_primitives",__file__=str(path))
    exec(compile(source,str(path),"exec"),n)
    m,plan,u,_=n["read_audit"]()
    need(sha(u)==UF2 and plan["candidate"]["uf2SHA256"]==UF2,"unexpected exact T075 payload")
    q=json.loads(pin(H/"T113-boot-native/boot-observed.json",
         "f73154bd18e3dd8093a60022de840a2cd472ca652f3edd1201d34382ed0d940f"))["binding"]
    t=json.loads(pin(H/"T117-native/inventory-after.json",
         "817093d248df7fb876d5fe6fe9241c34c4d6e4e487c544be5f7b29d6395f3290"))
    need(t["expected"] is True and t["snapshots"]==[q,q] and q["yd"]["fields"]["devnum"]=="76"
         and q["yd"]["sysInode"]==1651734 and q["yd"]["usbfsInode"]==3055
         and q["zero"]["fields"]["devnum"]=="42","exact held prior identity proof not matched")
    def incumbent(p,prior):
        now=n["snap_stable"](p["identity_snapshot"],"3-1")
        need(now==prior["yd"],"not exact p1d2 held at 003:076")
        return now
    n.update(OLD_ADDR="76",A=A,D=B,old=incumbent)
    pin(H/"T125-runner/t125-launch.py",LAU)
    stage=base64.b64decode(b"".join((D/"t125-runner.elf.b64").read_bytes().split()),validate=True)
    need(sha(stage)==ELF,"private runner is not exact T125 ELF")
    return n,m,plan,u,q,stage
def main(args):
    n,m,plan,u,prior,stage=inputs()
    if args==["--audit-only"]:
        n["event"]("file-only",candidate=plan["candidate"],footprint=plan["footprint"],hostRunnerSHA256=ELF)
        return
    need(args==["--load-only"] or len(args)==3 and args[0]=="--boot-only","unexpected exact mode")
    work=A if args==["--load-only"] else B
    work.mkdir(mode=0o700)
    os.environ["LC_ALL"]="C"
    n["event"]("phase" if work==A else "boot-wrapper",mode=args[0],sourceSHA256=sha(Path(__file__).read_bytes()),
               candidate=plan["candidate"],footprint=plan["footprint"])
    elf=A/"t125-runner.elf"
    if work==A:
        before=dict(yd=n["old"](m,prior),zero=n["zero"](m,prior))
        n["save"](work/"held-p1d2-preflight.json",before)
        with elf.open("xb") as f: f.write(stage)
        elf.chmod(0o700)
        pin(elf,ELF)
        b=n["run"](work,work/"t125-abi.log",[str(elf),"--abi-check"],timeout=4)
        need(b==b"libusb 1.0.26.11724 API 0x01000109 (no init/open)\n","T125 native ABI not exact")
        pin(elf,ELF); pin(H/"T125-runner/t125-launch.py",LAU)
        need(before==dict(yd=n["old"](m,prior),zero=n["zero"](m,prior)),"held preflight identity drift")
        n["event"]("named-bench-preflight",runnerSHA256=ELF,launcherSHA256=LAU,noUsbInitOrOpen=True)
        n["load"](m,plan,u,prior,work)
    else:
        pin(elf,ELF)
        n["boot"](m,plan,prior,work,args[1],args[2])
if __name__=="__main__":
    try: main(sys.argv[1:])
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        print(json.dumps(dict(kind="stop",error=f"{type(e).__name__}: {e}",retry=False)),flush=True)
        sys.exit(1)
