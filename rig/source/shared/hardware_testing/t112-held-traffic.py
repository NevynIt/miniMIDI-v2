#!/usr/bin/env python3
"""T112 #1785: held b1v1 identity and one T007 traffic capture; no load/reset paths."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys

H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
L=H/"T109-load-native"
B=H/"T109-boot-native"
T=H/"T112-traffic-native"

def require(ok,message):
    if not ok: raise ValueError(message)
def sha(x): return hashlib.sha256(x).hexdigest()
def pin(p,s):
    b=p.read_bytes()
    require(sha(b)==s,f"wrong fixed SHA256: {p}")
    return b
def rows(s): return [json.loads(l) for l in s.splitlines() if l.startswith("{")]

def inputs():
    src=pin(H/"t109-boot1.py","d4186b1ac61d88cae565b39cf95cdfc8ea2d3020f3d98cc95bf3e4e60cb6bf88")
    old=b'y["fields"]["manufacturer"]=="MiniMIDI"'
    require(src.count(old)==1,"manufacturer assertion not uniquely identified")
    ns=dict(__name__="t112_traffic_import_only",__file__=str(H/"t109-boot1.py"))
    exec(compile(src.replace(old,b'y["fields"]["manufacturer"]=="miniMIDI"'),ns["__file__"],"exec"),ns)
    ops,m,prior,uf2,desc=ns["audit"]()
    # Hard case-sensitive literal comes from the exact image's linked bank.
    flat=b"".join(uf2[i+32:i+288] for i in range(0,len(uf2),512))
    require(struct.unpack_from("<I",flat,0xf64)==(0x100054f8,) and flat[0x54f8:0x5501]==b"miniMIDI\0",
            "did not validate exact linked index-1 literal")
    ld,events=ns["primary"](L/"bench-shell-primary.json",
           "30e18ddeae122a258783f07d6a86bb5a36a66c12b875aeb05f858a5f048fde7b","verified-load-only")
    raw=pin(L/"picotool-load-raw.log","6a0e122d3b0e59b7dad2f80d2e2ae98ba9af1025942695f6832141e65f96c3e5")
    require(ld["writerSHA256"]==sha(raw) and ops["check_writer"](raw)==ld["summary"] and ld["romAddress"]=="73",
            "exact writer gate unavailable")
    bp=json.loads(pin(B/"bench-shell-primary.json",
                     "e22490419652c6ae5737ea265ce8a2c83bb23302ab657b7781cc4e0aabe8c17b"))
    hist=rows(bp["output"])
    commands=[r for r in hist if r["kind"]=="command"]
    returns=[r for r in hist if r["kind"]=="command-return"]
    require(bp["exit_code"]==1 and bp["timed_out"] is bp["truncated"] is False
            and len(commands)==len(returns)==1 and commands[0]["argv"][-6:]==["-c","init","-c","reset run","-c","shutdown"]
            and returns[0]["rc"]==0 and hist[-1]["kind"]=="stop" and
            hist[-1]["error"]=="ValueError: fresh app binding, full linked descriptor or manufacturer mismatch",
            "original boot stop/command receipt unexpectedly changed")
    raw=pin(B/"openocd-reset-run.log","fe3d13d79ca2a72ff7face77a9cac9edf31b85ef041250dde6e1c79becf73246")
    require(returns[0]["sha256"]==sha(raw),"original reset command log mismatch")
    bs=rows(pin(B/"boot-samples.jsonl",
                "ab26ff84eca4f2b6b7ecc0bed512484e852eea2c3e7b611e979eaae372e93db9").decode("utf8"))
    seen=[r for r in bs if r["state"]=="candidate-configured"]
    require(len(seen)==1 and seen[0]==bs[-1],"no original unique configured sample")
    y,z=seen[0]["yd"],seen[0]["zero"]
    field=y["fields"]
    require(z==prior["zero"] and (y["sysDev"],y["sysInode"],y["usbfsDev"],y["usbfsInode"],y["rdev"])==
            (158,1647641,7,3028,"189:329") and (field["busnum"],field["devnum"],field["idVendor"],
              field["idProduct"],field["bConfigurationValue"],field["serial"],field["product"],field["manufacturer"])==
            ("3","74","cafe","4009","1","5044187858B16B0C","MiniMIDI V2 Boot1 YD b1v1","miniMIDI") and
            y["descriptorHex"]==desc.hex(),"original configured sample is not exact cleared instance")
    return ns,ops,m,prior,desc,dict(yd=y,zero=z)

def main(args):
    ns,ops,m,prior,desc,expected=inputs()
    emit,save=ops["event"],ops["save"]
    if args==["--audit-only"]:
        emit("offline-input-check",heldSample=expected["yd"]["fields"]["devnum"],originalBootExit=1,boardIO=False)
        return
    require(args==["--capture-only"],"expected one separately released held-instance traffic step")
    T.mkdir(mode=0o700)
    emit("scope",mode="held-instance-capture-only",sourceSHA256=sha(Path(__file__).read_bytes()))
    def identity():
        b,s=ns["app"](m,ops,prior,expected["yd"],desc)
        require(b==expected,"same 3-1 / Zero parent/char/descriptor guard changed")
        return dict(binding=b,strings=s)
    before=identity()
    save(T/"identity-before.json",before)
    col=T/"collector.py"
    col.write_bytes(pin(H/"t007-acquire.py",ns["COL"]))
    pin(col,ns["COL"])
    acquisition=ns["plan"](expected["yd"])
    acquisition["refs"]["buildLoad"]="T109-load-native/bench-shell-primary.json + T109-boot-native/bench-shell-primary.json (original boot guard stop retained)"
    acquisition["refs"]["descriptors"]="T109-boot-native/boot-samples.jsonl + T112-traffic-native/identity-{before,after}.json"
    save(T/"acquisition.json",acquisition)
    out,err=T/"capture.jsonl",T/"capture.stderr"
    cmd=[sys.executable,"-I","-B","-u",str(col),"acquire",str(T/"acquisition.json")]
    emit("collector-start",argv=cmd,expectedLifecycleControl=False)
    with out.open("xb") as o,err.open("xb") as e:
        r=subprocess.run(cmd,cwd=T,stdout=o,stderr=e,timeout=24,check=False)
    emit("collector-return",rc=r.returncode,stdoutSHA256=sha(out.read_bytes()),stderrSHA256=sha(err.read_bytes()))
    parsed=rows(out.read_text())
    require(r.returncode==1 and not err.stat().st_size and len(parsed)==2 and
            [e["kind"] for e in parsed]==["plan","receipt"],"incomplete T007 capture; inspect original")
    rr=parsed[1]; evidence=rr["evidence"]; c=evidence["capture"]
    require(rr["completeTransport"] is True and len(evidence["events"])==18 and not c["residual"] and
            not c["usbEvents"] and c["errors"]==["missing USB uevent delivery control"],
            "T007 transfer/identity/lifecycle evidence differs; inspect original first stop")
    for k in ("initial","final"):
        quiet=rr["quietWindows"][k]
        require(quiet["state"]=="complete" and quiet["requiredUs"]==250000 and
                quiet["endUs"]-quiet["startUs"]>=250000,"quiet poll missing/incomplete")
    after=identity()
    save(T/"identity-after.json",after)
    require(before==after,"post-exchange passive identity differs")
    save(T/"plan.json",parsed[0]["plan"])
    save(T/"evidence.json",evidence)
    emit("boot1-traffic-only",transferFrames=18,lifecycleQualified=False,probeUnchanged=True)

if __name__=="__main__":
    try: main(sys.argv[1:])
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        print(json.dumps(dict(kind="stop",error=f"{type(e).__name__}: {e}",retry=False)),flush=True)
        sys.exit(1)
