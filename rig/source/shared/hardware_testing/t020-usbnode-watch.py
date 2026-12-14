#!/usr/bin/env python3
"""Read-only bounded watch of projected USB character-node names.
This records node events, not kernel USB uevents or authoritative DEVPATH.
"""
import argparse
import ctypes as c
import json
import os
from pathlib import Path
import select
import stat
import struct
import sys
import time

BUS = Path("/dev/bus/usb/003")
PORT = Path("/sys/bus/usb/devices/3-1")
NAMES = {
    0x40:"MOVED_FROM",0x80:"MOVED_TO",0x100:"CREATE",0x200:"DELETE",
    0x400:"DELETE_SELF",0x800:"MOVE_SELF",0x2000:"UNMOUNT",0x4000:"Q_OVERFLOW",
    0x8000:"IGNORED",0x40000000:"ISDIR",
}
SELF_OR_LOSS = 0x400|0x800|0x2000|0x4000|0x8000
WATCH_MASK = 0x40|0x80|0x100|0x200|0x400|0x800|0x2000|0x01000000 # IN_ONLYDIR
HEADER=struct.Struct("=iIII")


def us(): return time.monotonic_ns()//1000


def emit(kind,**e):
    print(json.dumps(dict(kind=kind,us=us(),**e),separators=(",",":")),flush=True)


def topology():
    """When available, independently associate 3-1 sysfs to the projected char node."""
    try:
        p=PORT.resolve(strict=True)
        s=p.stat()
        keys=("busnum","devnum","dev","idVendor","idProduct","product","serial","bConfigurationValue")
        a={f:(p/f).read_text().rstrip("\n") for f in keys}
        if a["busnum"]!="3":
            raise ValueError(f"3-1 bus not 3: {a}")
        node=BUS/f'{int(a["devnum"]):03d}'
        projection=None
        try:
            n=node.lstat()
            projection=dict(path=str(node),isChar=stat.S_ISCHR(n.st_mode),inode=n.st_ino,
                            fsDev=n.st_dev,major=os.major(n.st_rdev),minor=os.minor(n.st_rdev))
            projection["matchesSysfsDev"] = projection["isChar"] and a["dev"]==f'{projection["major"]}:{projection["minor"]}'
        except FileNotFoundError:
            pass
        if p.stat().st_ino!=s.st_ino or (p/"devnum").read_text().strip()!=a["devnum"]:
            raise ValueError("sysfs generation changed during snapshot")
        return dict(state="present",port="3-1",devPath=str(p),devInode=s.st_ino,sysfs=a,projectedNode=projection)
    except FileNotFoundError:
        return dict(port="3-1",state="incomplete" if PORT.exists() else "absent")
    except (OSError,ValueError) as e:
        return dict(port="3-1",state="error",error=str(e))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--seconds",type=int,required=True,choices=range(1,121),metavar="1..120")
    s=p.parse_args()
    libc=c.CDLL(None,use_errno=True)
    for name,args in (("inotify_init1",[c.c_int]),("inotify_add_watch",[c.c_int,c.c_char_p,c.c_uint32])):
        f=getattr(libc,name);f.argtypes=args;f.restype=c.c_int
    fd=libc.inotify_init1(os.O_NONBLOCK|os.O_CLOEXEC)
    if fd<0:
        n=c.get_errno()
        emit("watch-error",error=f"inotify_init1: {os.strerror(n)}",errno=n)
        return 1
    errors,events,start=[],0,None
    ended=None
    def fail(msg):
        errors.append(msg);emit("watch-error",error=msg)
    try:
        pre=BUS.stat()
        if not stat.S_ISDIR(pre.st_mode):
            raise ValueError(f"not directory: {BUS}")
        wd=libc.inotify_add_watch(fd,os.fsencode(str(BUS)),WATCH_MASK)
        if wd<0:
            n=c.get_errno()
            raise OSError(n,os.strerror(n),str(BUS))
        start=us()
        cur=BUS.stat()
        if (pre.st_dev,pre.st_ino)!=(cur.st_dev,cur.st_ino):
            raise ValueError("directory instance changed while adding watch")
        emit("watch-ready",path=str(BUS),directoryDev=cur.st_dev,directoryInode=cur.st_ino,wd=wd,
             startUs=start,seconds=s.seconds,qualification="unqualified projected node source; requires positive control")
        emit("identity-before",snapshot=topology())
        pfd=select.poll()
        pfd.register(fd,select.POLLIN)
        deadline=start+s.seconds*1_000_000
        def drain():
            nonlocal events
            for _ in range(512):
                try:
                    data=os.read(fd,65536)
                except BlockingIOError:
                    return
                if not data:
                    raise ValueError("unexpected inotify EOF")
                off=0
                while off<len(data):
                    if len(data)-off<HEADER.size:
                        raise ValueError("truncated inotify header")
                    d,m,k,n=HEADER.unpack_from(data,off)
                    off+=HEADER.size
                    if n>len(data)-off:
                        raise ValueError("truncated inotify name")
                    b=data[off:off+n]
                    off+=n
                    events+=1
                    emit("node-event",wd=d,mask=m,cookie=k,name=os.fsdecode(b.split(b"\0",1)[0]),nameRawHex=b.hex(),
                         flags=[v for bit,v in NAMES.items() if m&bit],reader="inotify; receipt timestamp only")
                    if m&SELF_OR_LOSS:
                        fail(f"inotify loss/watch-removal flags {m:#x}; entire window incomplete")
                    elif d!=wd:
                        fail(f"unexpected watch descriptor {d}; window incomplete")
                    elif m & (0x40|0x80) and not k:
                        fail("rename flag with no correlation cookie; window ambiguous")
            raise RuntimeError("excessive inotify backlog; capture incomplete")
        while not errors and us()<deadline:
            cur=BUS.stat()
            if (pre.st_dev,pre.st_ino)!=(cur.st_dev,cur.st_ino):
                raise ValueError("path now resolves to a different directory instance")
            for _,flags in pfd.poll(min(100,max(0,(deadline-us()+999)//1000))):
                if flags & (select.POLLNVAL|select.POLLERR|select.POLLHUP):
                    raise ValueError(f"inotify poll failed flags {flags:#x}")
                drain()
        emit("identity-after",snapshot=topology())
        drain()
        ended=us()
        cur=BUS.stat()
        if (pre.st_dev,pre.st_ino)!=(cur.st_dev,cur.st_ino):
            raise ValueError("path changed before final drain")
    except (OSError,ValueError,RuntimeError) as e:
        fail(str(e))
    finally:
        if ended is None:
            ended=us()
        os.close(fd)
    emit("watch-end",path=str(BUS),startUs=start,endUs=ended,events=events,errors=errors,
         qualification="not qualified without matched real transition; socket queue only, no upstream projection loss proof")
    return int(bool(errors))


if __name__=="__main__":
    sys.exit(main())
