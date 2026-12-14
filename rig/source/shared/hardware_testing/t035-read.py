#!/usr/bin/env python3
"""One explicitly released T035 status read, no MIDI/reset/program path."""
from hashlib import sha256
import json
import os
from pathlib import Path
import runpy
import secrets
import select
import stat
import sys
import time

S = Path(os.environ["TINYRIG_SHARED"]) / "hardware_testing"
A = S.parent / "architect"
SRC = S / "T032-traffic-native/capture.jsonl"
HIGH = S / "T035-native"
SHA = {
    S/"t026-collect.py":"feff654b0cfa1bcf7be39349d0bff41a6bc978d8ae08ab61f3c7261d19daad5c",
    S/"t007-acquire.py":"05db5021c6929580c888c29df896f303199edb243548fce368b41a0e7f61cac9",
    S/"t031-linked-descriptors.hex":"43838a3564ffc3317c07c9620c27e699860c8b13de446fe512e09fecc0a2c9fb",
}
GEN = dict(path="3-1", vid="cafe", pid="4009", serial="5044187858B16B0C", product="MiniMIDI V2 Reentry YD r2v1",
           bcdDevice="0201", config=1, bus=3, address=61)
RESP_US, QUIET_US = 2_000_000, 250_000


def us(): return time.monotonic_ns()//1000


def need(x,message):
    if not x:
        raise ValueError(message)


def main():
    for path, digest in SHA.items():
        need(sha256(path.read_bytes()).hexdigest()==digest,f"wrong pinned helper {path}")
    t26=runpy.run_path(str(S/"t026-collect.py"))
    t7=runpy.run_path(str(S/"t007-acquire.py"))
    spec=t26["inputs"](A/"T023-release.json",A/"T023-oracle.json")
    data=SRC.read_bytes()
    p,previous=(json.loads(line) for line in data.splitlines())
    p=p["plan"]
    need(p["generation"]==GEN and p["candidate"]["uf2Sha256"]==
         "15cb236fba9a251d4cfaa5c149e25263f67c83f9ea33bff928eddf7429c47b6c", "wrong recorded candidate")
    need(len(previous["epochs"])==1 and not previous["cut"],"wrong T032 reference; is not pre-cut")
    e=previous["epochs"][0]
    old=previous["frames"][-1]
    need((old["role"],old["direction"],old["stage"])==("cdc","RX","J2"),"missing original J2 raw frame")
    j2,j2rows=t26["decode_snapshot"](bytes.fromhex(old["hex"]),spec)
    k=int(p["K"],16)
    need(j2["challenge"]==int(p["tags"][2],16) and j2["token"]==k and
         j2["liveG"]>0 and j2["phase"]==1 and j2["musicRX"]==0 and j2["nrow"]==1,"wrong raw J2 reference")
    topo=e["before"]["localParent"]
    probe=previous["probeAfter"]
    want_raw=bytes.fromhex((S/"t031-linked-descriptors.hex").read_text())
    need(want_raw.hex()==e["before"]["descriptorHex"], "archived descriptor differs from first attempt")
    h=e["handles"]["cdc"]
    node=Path(h["node"])
    anc=Path(h["sysfsAncestor"])
    tag=None
    while tag is None or tag in p["tags"]:
        tag=f"{secrets.randbelow(2**32-1)+1:08X}"
    cmd=f"R {tag}\n".encode()
    log=HIGH/"capture.jsonl"
    rec=dict(kind="receipt",errors=[],io=[],quietWindows=[],before=None,after=None,closedUs=None)
    fd=None
    buf=bytearray()
    sent=False
    def snap():
        loc=t26["active_sysfs"]()
        need(loc==topo, "current USB parent/address/config/instance differs from T032")
        t26["check_local"](loc,GEN)
        need(t26["zero_probe"]()==probe==previous["probeBefore"],"Zero changed")
        parent=Path(loc["devPath"])
        raw=(parent/"descriptors").read_bytes()
        need(raw==want_raw, "current raw USB descriptor bytes differ")
        ss={}
        for i,expect in ((0,"Diagnostics"),(2,"Music")):
            pa=(parent/f"3-1:1.{i}").resolve(strict=True)
            need(pa.parent==parent,"wrong interface ancestry")
            b=(pa/"interface").read_bytes()
            need(b.rstrip(b"\n")==expect.encode(),"wrong actual interface string")
            ss[str(i)]=dict(path=str(pa/"interface"),hex=b.hex(),value=expect)
        tty=[x.resolve(strict=True) for x in Path("/sys/class/tty").glob("ttyACM*")]
        need([x for x in tty if parent in x.parents]==[anc],"CDC binding absent, different or ambiguous")
        iface=(parent/"3-1:1.0").resolve(strict=True)
        need(iface in anc.parents and (iface/"driver").resolve(strict=True).name=="cdc_acm", "wrong ACM interface/driver")
        mm=tuple(map(int,(anc/"dev").read_text().strip().split(":")))
        z=node.stat()
        need(stat.S_ISCHR(z.st_mode) and mm==(os.major(z.st_rdev),os.minor(z.st_rdev))==
             (h["rdevMajor"], h["rdevMinor"]) and z.st_ino==h["nodeInode"] and z.st_dev==h["nodeDev"],
             "same native ACM character device is no longer projected")
        if fd is not None:
            v=os.fstat(fd)
            need((v.st_dev,v.st_ino,v.st_rdev)==(z.st_dev,z.st_ino,z.st_rdev),"open ACM no longer matches projection")
        need(t26["active_sysfs"]()==loc,"USB identity changed while checking exact CDC")
        return dict(usb=GEN,sysfs=loc,probe=probe,descriptorHex=raw.hex(),strings=ss,
                    acm=dict(node=str(node),mm=mm,sysfsAncestor=str(anc),nodeInode=z.st_ino,nodeDev=z.st_dev))
    def poll_until(deadline, read_frame):
        pp=select.poll(); pp.register(fd,select.POLLIN)
        raw_start=len(rec["io"])
        desired=None
        while us()<deadline:
            snap()
            ready=pp.poll(min(20,max(0,(deadline-us()+999)//1000)))
            if not ready:
                continue
            for _,flags in ready:
                if flags & (select.POLLNVAL|select.POLLERR|select.POLLHUP):
                    rec["io"].append(dict(op="poll-error",us=us(),flags=flags))
                    raise ValueError(f"ACM poll failure {flags:#x}")
                if not flags & select.POLLIN:
                    continue
                start=us()
                try:
                    b=os.read(fd,1024)
                except BlockingIOError as ex:
                    rec["io"].append(dict(op="read",startUs=start,us=us(),count=None,errno=ex.errno))
                    continue
                except OSError as ex:
                    rec["io"].append(dict(op="read",startUs=start,us=us(),count=None,errno=ex.errno,error=str(ex)))
                    raise
                rec["io"].append(dict(op="read",startUs=start,us=us(),requested=1024,hex=b.hex(),count=len(b)))
                need(b,"ACM returned EOF")
                need(read_frame,"unsolicited/trailing ACM input")
                buf.extend(b)
                desired=t26["frame_length"](buf,"R2S1")
                if desired is not None and len(buf)>=desired:
                    need(us()<=deadline,"complete frame observed after deadline")
                    need(len(buf)==desired,"extra bytes following single R2S1 reply")
                    return bytes(buf),list(range(raw_start,len(rec["io"])))
        if read_frame:
            raise TimeoutError(f"R deadline; {len(buf)} partial bytes")
        return None,None
    with log.open("x") as f:
        def emit(o): f.write(json.dumps(o,separators=(",",":"))+"\n"); f.flush()
        try:
            rec["before"]=snap()
            emit(dict(kind="plan",us=us(),candidate=p["candidate"],gen=GEN,tag=tag,requestHex=cmd.hex(),
                      deadlineUs=RESP_US,initialQuietUs=QUIET_US,tailQuietUs=50_000,sourceRef=str(SRC),
                      sourceSHA256=sha256(data).hexdigest(),priorTags=p["tags"],priorJ2Frame=old))
            fd=t7["open_stream"](rec["before"]["acm"])
            rec["openUs"]=us()
            t7["raw_acm"](fd) # immediate 115200/raw and DTR; no reset command, flush or 1200-baud touch
            snap()
            for phase,duration in (("initial",QUIET_US),("singleRead",None),("tail",50_000)):
                if duration is not None:
                    start=us()
                    q=dict(stage=phase,startUs=start,requiredUs=duration,state="incomplete")
                    rec["quietWindows"].append(q)
                    try:
                        poll_until(start+duration,False)
                        q["state"]="complete"
                    finally:
                        q["endUs"]=us()
                    continue
                snap()
                start=us()
                sent=True
                try:
                    n=os.write(fd,cmd)
                except OSError as ex:
                    rec["io"].append(dict(op="write",startUs=start,us=us(),hex=cmd.hex(),requested=len(cmd),
                                          count=None,errno=ex.errno,error=str(ex)))
                    raise
                txend=us()
                rec["io"].append(dict(op="write",startUs=start,us=txend,hex=cmd.hex(),requested=len(cmd),
                                      count=n,actualHex=cmd[:n].hex()))
                need(n==len(cmd),"short ACM write, no retry")
                reply,indices=poll_until(txend+RESP_US,True)
                now,rows=t26["decode_snapshot"](reply,spec)
                rec.update(replyHex=reply.hex(),replyIO=indices,priorJ2=dict(header=j2,rows=j2rows),
                           current=dict(header=now,rows=rows))
                need(now["challenge"]==int(tag,16),"wrong tag")
                need(now["token"]==k and now["liveG"]==j2["liveG"]==now["armG"] and
                     now["uptimeUs"]>j2["uptimeUs"],"cannot attribute returned status to same boot/G")
                expect = [[{"g":j2["liveG"],"g+1":j2["liveG"]+1}.get(x,x) for x in row]
                          for row in spec["rows6LE32"][:4]]
                selected = ("phase","musicRX","wireRouterCalls","musicTX","xMask","nrow","fault")
                if [now[x] for x in selected]==[2,1,1,0,3,4,0] and rows==expect:
                    rec["observation"]="one A1 later visible as RX, original X72 acceptance, and redefine; exactly prior B retained at this snapshot"
                elif [now[x] for x in selected]==[j2[x] for x in selected] and rows==j2rows:
                    rec["observation"]="still B-only; A1 not reflected in this read"
                else:
                    rec["observation"]="same-boot response has a different runtime state; review original words"
            rec["after"]=snap()
        except (OSError,ValueError,TypeError,KeyError) as ex:
            rec["errors"].append(f"{type(ex).__name__}: {ex}")
            if buf and "replyHex" not in rec:
                rec["unassembledHex"]=buf.hex()
        finally:
            if fd is not None:
                try:
                    os.close(fd)
                except OSError as ex:
                    rec["errors"].append(f"ACM close: {ex}")
                rec["closedUs"]=us()
            rec["writeAttempted"]=sent
            rec["us"]=us()
            emit(rec)
    print("T035 original capture:",log)
    print("observation:",rec.get("observation"))
    print("errors:",rec["errors"])
    for k in ("priorJ2","current"):
        if k in rec:
            print(k,{x:rec[k]["header"][x] for x in ("uptimeUs","phase","liveG","musicRX","wireRouterCalls","musicTX","xMask","nrow","fault")})
            print(k+" rows:",rec[k]["rows"])
    return 1 if rec["errors"] else 0


if __name__=="__main__":
    HIGH.mkdir() # one attempt only, preserve originals
    try:
        sys.exit(main())
    except (OSError,ValueError,TypeError,KeyError) as e:
        print(f"T035 STOP before raw ACM open: {e}",file=sys.stderr)
        sys.exit(1)
