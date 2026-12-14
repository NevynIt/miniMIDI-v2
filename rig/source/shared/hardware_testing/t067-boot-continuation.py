#!/usr/bin/env python3
"""T067 #1293 verified-load checkpoint only. Cannot invoke writer or ROM entry."""
import hashlib, json, os, sys
from pathlib import Path
import subprocess

H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
A=H/"T067-load-native"
PRE=H/"T067-boot-native"
D=H/"T067-boot-continuation-native"
P=H/"t067-load-boot.py"
BIND_SHA="e12e6d1c909ac8a418012c261bb726c407143579e9e544f0e89637ce505f18f2"
WRITER_SHA="65146f0cdcd93f0b37ab968670a35d09dd5272bb6dc114a731141c9755a52a1c"
LOAD_PRIMARY_SHA="be92c347ad63a036023485abdabb85166c1eee876fe47219b72d86536d66dad8"
STOP_PRIMARY_SHA="bf98714c80d9b4fdd674c46129d4ed5abd9f18031468a83beb0ae237e8417fb5"
def checked():
    b=P.read_bytes()
    if hashlib.sha256(b).hexdigest()!="c7eb64602cd597c905c28496b377cb219109732389f89ed7c5e0d2d5c55b0936":
        raise ValueError("changed pinned original")
    g=dict(__name__="t067_exact",__file__=str(P))
    exec(compile(b,str(P),"exec"),g)
    return g
def primary(v,path,digest,exit_code):
    t=json.loads(v["pin"](path,digest))
    v["need"](type(t["exit_code"]) is int and t["exit_code"]==exit_code and
              t["timed_out"] is False and t["truncated"] is False,"unexpected primary runner status")
    return [json.loads(l) for l in t["output"].splitlines() if l.startswith("{")]
def gate(v):
    m,p,u,prior=v["read_audit"]()
    load=primary(v,A/"bench-shell-primary.json",LOAD_PRIMARY_SHA,0)
    stop=primary(v,PRE/"bench-shell-primary.json",STOP_PRIMARY_SHA,1)
    n=v["need"]
    n([r["kind"] for r in stop]==["phase","stop"] and
      stop[0]["mode"]=="--boot-only" and stop[1]["error"]=="ValueError: unclean outer writer status" and
      not (PRE/"openocd-reset-run.log").exists(),"not the original no-command boot stop")
    q=json.loads(v["pin"](A/"writer-pass.json",BIND_SHA))
    w=v["pin"](A/"picotool-load-raw.log",WRITER_SHA)
    want=dict(clean=True,rawSHA256=WRITER_SHA)
    n(q["candidate"]==p["candidate"] and q["footprint"]==v["FOOT"] and q["writer"]==want and
      q["writerSummary"]==v["check_writer"](w),"verified-load receipt disagreement")
    l=[r for r in load if r["kind"]=="verified-load-only"]
    n(len(l)==1 and l[0]["checkpointSHA256"]==BIND_SHA and l[0]["writerSHA256"]==WRITER_SHA and
      l[0]["romAddress"]=="69","primary result not tied to exact writer")
    y=q["romBinding"]["yd"]
    n((y["fields"]["devnum"],y["fields"]["serial"],y["sysDev"],y["sysInode"],
       y["usbfsDev"],y["usbfsInode"],y["rdev"])==("69","E0C9125B0D9B",158,1441469,7,2972,"189:324"),
      "wrong held-ROM incarnation")
    return m,p,prior,q
def main():
    v=checked()
    m,p,prior,q=gate(v)
    event,save,n=v["event"],v["save"],v["need"]
    if sys.argv[1:]==["--audit-only"]:
        event("verified-file-only-handoff",primaryLoadSHA256=LOAD_PRIMARY_SHA,primaryStopSHA256=STOP_PRIMARY_SHA,
              unchangedWriterSHA256=WRITER_SHA); return
    n(sys.argv[1:]==["--one-boot-authorized"],"wrong mode")
    D.mkdir(mode=0o700)
    event("phase",mode="one-boot-only-continuation",sourceSHA256=v["sha"](Path(__file__).read_bytes()),
          loadPrimarySHA256=LOAD_PRIMARY_SHA,preflightStopPrimarySHA256=STOP_PRIMARY_SHA,writerSHA256=WRITER_SHA)
    same=v["rom"](m,prior,D,q["romBinding"])
    save(D/"before-reset-rom.json",same)
    v["ocd"](D,D/"openocd-reset-run.log","boot")
    y=v["await_fresh"](D/"boot-samples.jsonl",m,prior,same["yd"],"app")
    n(y["descriptorHex"]==p["linkedDescriptorHex"] and y["fields"]["manufacturer"] is None,
      "exact 52-byte linked or missing-manufacturer check failed")
    z=v["zero"](m,prior)
    n(z==same["zero"] and y==v["snap_stable"](m["identity_snapshot"],"3-1"),"fresh app/probe drift")
    d=dict(schema="T064-T066-verified-boot-v1",candidate=p["candidate"],footprint=v["FOOT"],
           writer=q["writer"],reset=dict(clean=True,rawSHA256=v["sha"]((D/"openocd-reset-run.log").read_bytes())),
           rom=dict(devnum=69,sysInode=1441469),binding=dict(yd=y,zero=z))
    save(D/"verified-boot.json",d)
    event("fresh-boot-only",address=y["fields"]["devnum"],identity=d["binding"],
          bootSHA256=v["sha"]((D/"verified-boot.json").read_bytes()),observerInvoked=False)

if __name__=="__main__":
    try: main()
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        print(json.dumps(dict(kind="stop",error=f"{type(e).__name__}: {e}")),flush=True)
        sys.exit(1)
