#!/usr/bin/env python3
"""Read only projection metadata. No USB endpoint, probe or target open."""
import hashlib
import json
import os
from pathlib import Path
import stat
import sys
import time

sysusb = Path("/sys/bus/usb/devices")
phase = sys.argv[1]
status = dict(kind="inventory", phase=phase, startUs=time.monotonic_ns()//1000, errors=[])
try:
    yd = sysusb/"3-1"
    try:
        yd.lstat()
    except FileNotFoundError:
        status["yd"] = dict(path=str(yd), state="absent")
    else:
        status["yd"] = dict(path=str(yd), state="occupied-or-incomplete")
        for a in ("busnum","devnum","idVendor","idProduct","serial","product","bConfigurationValue"):
            try:
                status["yd"][a] = (yd/a).read_text().strip()
            except OSError:
                pass
        raise ValueError("unexpected entry/reappearance at 3-1")
    zero = (sysusb/"3-2").resolve(strict=True)
    s = zero.stat()
    fields = ("busnum","devnum","idVendor","idProduct","serial","product","bConfigurationValue","dev")
    z = {a:(zero/a).read_text().rstrip("\n") for a in fields}
    node = Path("/dev/bus/usb/003/042")
    n = node.lstat()
    desc = (zero/"descriptors").read_bytes()
    status["zero"] = dict(path=str(zero), rootDev=s.st_dev, rootInode=s.st_ino, fields=z,
                          char=dict(path=str(node), dev=n.st_dev, inode=n.st_ino,
                                    isChar=stat.S_ISCHR(n.st_mode), major=os.major(n.st_rdev), minor=os.minor(n.st_rdev)),
                          descriptorHex=desc.hex(), descriptorSHA256=hashlib.sha256(desc).hexdigest())
    expect = dict(zip(fields,("3","42","2e8a","000c","5044466888A8CC1C",
                              "Debugprobe on Pico (CMSIS-DAP)","1","189:297")))
    if not (z == expect and stat.S_ISCHR(n.st_mode) and
            (s.st_dev,s.st_ino,n.st_dev,n.st_ino,os.major(n.st_rdev),os.minor(n.st_rdev)) ==
            (158,458308,7,2425,189,297) and tuple(zero.parts[-2:]) == ("usb3","3-2")):
        raise ValueError("Zero does not match T045 exact topology/instance/rdev and serial")
    if zero.stat().st_ino != s.st_ino or node.lstat().st_ino != n.st_ino:
        raise ValueError("Zero projection changed during snapshot")
except (OSError,ValueError) as e:
    status["errors"].append(f"{type(e).__name__}: {e}")
finally:
    status["endUs"] = time.monotonic_ns()//1000
    print(json.dumps(status),flush=True)
sys.exit(1 if status["errors"] else 0)
