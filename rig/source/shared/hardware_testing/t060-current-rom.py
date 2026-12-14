#!/usr/bin/env python3
"""T060 continuation of observation only: metadata + at most one exact idle IN."""
import hashlib
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
import time

US=Path("/sys/bus/usb/devices")
OLD=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
IDLE=Path(os.environ["TINYRIG_SHARED"])/"environment/T016/rom-idle.py"
EXPECTED_ROM_DESC="227797fcc3136c9552b4a5a74089fc31849bbdc7f9830b5b791100107f79da05"
DESC_ZERO="f695477c44bb7eaf18a11dfd097f7b3362ad04372fe93ac6f08a9f89d2f94e6a"


def need(ok,message):
    if not ok: raise ValueError(message)


def sha(b): return hashlib.sha256(b).hexdigest()


def pin(p,want):
    b=p.read_bytes()
    need(sha(b)==want,f"bad exact file {p}")
    return b


def us(): return time.monotonic_ns()//1000


def emit(kind,**x): print(json.dumps(dict(kind=kind,us=us(),**x),separators=(",",":")),flush=True)


def snapshot(port):
    link=US/port
    try:
        p=link.resolve(strict=True)
        s=p.stat()
        names=("busnum","devnum","idVendor","idProduct","bConfigurationValue","serial","product","dev","speed")
        r={k:(p/k).read_text().rstrip("\n") for k in names}
        bus,num=int(r["busnum"]),int(r["devnum"])
        node=Path(f"/dev/bus/usb/{bus:03d}/{num:03d}")
        n=node.lstat()
        raw=(p/"descriptors").read_bytes()
        need(bus==3 and p.name==port and p.parent.name=="usb3","unexpected native topology")
        need(stat.S_ISCHR(n.st_mode) and r["dev"]==f"{os.major(n.st_rdev)}:{os.minor(n.st_rdev)}","wrong USB char slice")
        need(link.resolve(strict=True)==p and (p.stat().st_dev,p.stat().st_ino)==(s.st_dev,s.st_ino) and
             (p/"devnum").read_text().strip()==r["devnum"] and node.lstat()==n and (p/"descriptors").read_bytes()==raw,
             "USB instance/descriptor changed while sampling")
        return dict(state="present",port=port,path=str(p),fsDev=s.st_dev,inode=s.st_ino,node=str(node),nodeDev=n.st_dev,
                    nodeInode=n.st_ino,nodeRdev=r["dev"],fields=r,descriptorHex=raw.hex(),descriptorSHA256=sha(raw))
    except FileNotFoundError as e:
        return dict(state="not-observed",port=port,reason=str(e))


def check_zero(z):
    need(z["state"]=="present" and (z["fsDev"],z["inode"],z["nodeDev"],z["nodeInode"],z["nodeRdev"])==(158,458308,7,2425,"189:297"),
         "exact unchanged Zero projection not established")
    a=z["fields"]
    need(tuple(a[k] for k in ("busnum","devnum","idVendor","idProduct","bConfigurationValue","serial","product"))==
         ("3","42","2e8a","000c","1","5044466888A8CC1C","Debugprobe on Pico (CMSIS-DAP)") and
         z["descriptorSHA256"]==DESC_ZERO,"unchanged Zero identity not established")


def check_rom(r,expected):
    need(r["state"]=="present",f"3-1 ROM not observed: {r}")
    a=r["fields"]; num=int(a["devnum"])
    need(1<=num<=127 and num!=65 and r["inode"]!=1386981 and
         tuple(a[k] for k in ("busnum","idVendor","idProduct","bConfigurationValue","serial","product"))==
         ("3","2e8a","0003","1","E0C9125B0D9B","RP2 Boot"),"not exact fresh same-port ROM")
    raw=bytes.fromhex(r["descriptorHex"])
    # Full pinned PICOBOOT-only descriptor, independently checked in T019:
    # bcdDevice0100/config1, vendor alt0 IF0, bulk OUT03 + IN84, no MSC.
    need(raw==expected,"exact qualified ROM descriptor mismatch; no request")
    return num,a["serial"]


def main():
    dest=Path(sys.argv[1])
    h=OLD/"T060-load-native"
    pre=pin(h/"verified-load.log","4fb9bf4b46a4a508bd3d4e56f05b52eb5ba100188cb157dadf5d40e718d6f1ed")
    resume=pin(h/"openocd-resume.log","c41ae8cf53bc86f434f27ae7d629ce54d6166a9a0322aa7b03946ca97233cd26")
    pin(IDLE,"5b5fbcc9501458d56fccce3d81132ec09b9b01bbbc048a969f204f5feca42754")
    expected=bytes.fromhex(pin(OLD/"T019-native/rom-descriptors.hex",EXPECTED_ROM_DESC).decode())
    need(b"T019_RESUME_RETURNED" in resume and b"runner_exit=1 phase=fresh-ROM-identity-and-idle" in pre and
         not (h/"picotool-load-raw.log").exists() and not (h/"verify-pass").exists(),
         "not original stopped before-writer T060")
    attempted=False
    errors=[]
    before=None
    try:
        z=snapshot("3-2"); r=snapshot("3-1")
        before=(z,r)
        emit("before",zero=z,yd=r)
        check_zero(z)
        num,serial=check_rom(r,expected)
        # Reverification is passive metadata only. No fallback or polling/retry.
        z1=snapshot("3-2"); r1=snapshot("3-1")
        emit("pre-status",zero=z1,yd=r1)
        need((z1,r1)==before,"tuple/state changed before one ROM status request")
        attempted=True
        t=us()
        cmd=[sys.executable,"-I","-B",str(IDLE),"--address",str(num),"--serial",serial,"--interface","0"]
        x=subprocess.run(cmd,capture_output=True,timeout=4)
        end=us()
        (dest/"rom-idle.json").write_bytes(x.stdout)
        (dest/"rom-idle.stderr").write_bytes(x.stderr)
        emit("one-status",startUs=t,endUs=end,rc=x.returncode,stdoutHex=x.stdout.hex(),stderrHex=x.stderr.hex(),
             setupHex="c142000000001000",bus=3,address=num,serial=serial,interface=0)
        need(x.returncode==0 and not x.stderr,"one idle request did not complete cleanly")
        y=json.loads(x.stdout)
        need(y==dict(result="fresh_idle",port="3-1",bus=3,address=num,serial=serial,interface=0,
                     token=0,status=0,command=0,in_progress=0,status_hex="00"*16),
             "unexpected fresh exact 16-zero idle result")
    except (OSError,ValueError,TypeError,subprocess.TimeoutExpired) as e:
        errors.append(f"{type(e).__name__}: {e}")
        if isinstance(e,subprocess.TimeoutExpired):
            (dest/"rom-idle.json").write_bytes(e.output or b"")
            (dest/"rom-idle.stderr").write_bytes(e.stderr or b"")
    finally:
        if attempted:
            try:
                zz=snapshot("3-2"); rr=snapshot("3-1"); emit("after",zero=zz,yd=rr)
                need((zz,rr)==before,"tuple changed after one ROM status request")
            except (OSError,ValueError) as e:
                errors.append(f"after: {type(e).__name__}: {e}")
        emit("receipt",statusAttempted=attempted,observedFreshIdle=attempted and not errors,errors=errors)
    return int(bool(errors))


if __name__=="__main__":
    try: sys.exit(main())
    except (OSError,ValueError,TypeError) as e:
        emit("error",error=str(e))
        sys.exit(2)
