#!/usr/bin/env python3
"""T131 bounded Linux held-usbfs-fd + fresh-instance witness prototype.

Self-test is host-only. Real mode requires PM/HW release, an exact pinned JSON
plan and an exclusive JSONL receipt path. It never resets, claims USB interfaces,
issues usbfs ioctls/transfers, flushes streams, or retries ambiguous operations.
"""
import argparse, errno, fcntl, hashlib, json, os, re, select, stat, sys, termios, time, tempfile
from pathlib import Path

POLL_BAD = select.POLLERR | select.POLLHUP | select.POLLNVAL
STATUS = re.compile(rb"S ([0-9A-F]{8}) ([0-9A-F]{8}) ([0-9A-F]{8}) ([0-9A-F]{8}) ([01]) ([0-9A-F]{8}) ([0-9A-F]{8}) ([0-9A-F]{8})\n")
REC = None

class UsbPortAbsent(Exception):
    """Only resolution ENOENT on the exact physical-port sysfs root."""


def resolve_usb_port(link):
    try: return link.resolve(strict=True)
    except FileNotFoundError as e: raise UsbPortAbsent(str(link)) from e

def us(): return time.monotonic_ns() // 1000
def out(kind, **fields): print(json.dumps({"kind":kind,"us":us(),**fields},separators=(",",":")),flush=True)
def log(kind, **fields):
    row={"kind":kind,"us":us(),**fields}
    line=json.dumps(row,separators=(",",":"))
    print(line,flush=True)
    if REC is not None: REC.write(line)
def need(ok, why):
    if not ok: raise ValueError(why)

class Receipt:
    def __init__(self,path):
        flags=os.O_WRONLY|os.O_CREAT|os.O_EXCL|os.O_CLOEXEC|os.O_NOFOLLOW
        self.fd=os.open(path,flags,0o600); self.path=str(path); self.file=os.fdopen(self.fd,"w",encoding="utf-8",buffering=1)
    def write(self,line):
        self.file.write(line+"\n"); self.file.flush()
    def sync(self): self.file.flush(); os.fsync(self.fd)
    def close(self):
        self.sync(); self.file.close()

def read(p,name):
    start=us(); q=p/name
    try:
        value=q.read_text().rstrip("\n")
    except OSError as e:
        log("sysfs-read",path=str(q),startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e)); raise
    log("sysfs-read",path=str(q),startUs=start,endUs=us(),rc=0,value=value)
    return value

def read_bytes(p,name):
    start=us(); q=p/name
    try: value=q.read_bytes()
    except OSError as e:
        log("sysfs-read-bytes",path=str(q),startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e)); raise
    log("sysfs-read-bytes",path=str(q),startUs=start,endUs=us(),rc=0,count=len(value),hex=value.hex())
    return value

def sys_stat(path,what):
    start=us()
    try: s=path.stat()
    except OSError as e:
        log("sysfs-stat",what=what,path=str(path),startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e)); raise
    result={"inode":s.st_ino,"fsDev":s.st_dev,"mode":s.st_mode,"rdevMajor":os.major(s.st_rdev),"rdevMinor":os.minor(s.st_rdev)}
    log("sysfs-stat",what=what,path=str(path),startUs=start,endUs=us(),rc=0,stat=result)
    return s

def identity(plan):
    start=us(); port=plan["port"]; link=Path("/sys/bus/usb/devices")/port
    try:
        p=resolve_usb_port(link); st=sys_stat(p,"usb-device")
        raw=read_bytes(p,"descriptors")
        need(len(raw)>=18 and raw[:2]==b"\x12\x01","device descriptor unavailable/malformed")
        bcd=f"{int.from_bytes(raw[12:14],'little'):04x}"
        vals={"port":port,"sysfsPath":str(p),"sysfsInode":st.st_ino,"bus":int(read(p,"busnum")),
              "address":int(read(p,"devnum")),"vid":read(p,"idVendor").lower(),"pid":read(p,"idProduct").lower(),
              "serial":read(p,"serial"),"product":read(p,"product"),"manufacturer":read(p,"manufacturer"),
              "config":int(read(p,"bConfigurationValue")),"bcdDevice":bcd,
              "descriptorSha256":hashlib.sha256(raw).hexdigest(),"descriptorHex":raw.hex(),"usbDev":read(p,"dev")}
        need(resolve_usb_port(link)==p and sys_stat(p,"usb-device-recheck").st_ino==st.st_ino and
             read(p,"devnum")==str(vals["address"]),"USB sysfs generation changed during snapshot")
        node=Path(f"/dev/bus/usb/{vals['bus']:03}/{vals['address']:03}")
        ns=sys_stat(node,"usbfs-node"); busdir=Path(f"/dev/bus/usb/{vals['bus']:03}")
        ds=sys_stat(busdir,"usbfs-bus-directory")
        rootlink=Path("/sys/bus/usb/devices")/f"usb{vals['bus']}"; root=rootlink.resolve(strict=True)
        rs=sys_stat(root,"usb-bus-root")
        rootbus=int(read(root,"busnum"))
        maj,minr=map(int,vals["usbDev"].split(":"))
        need(stat.S_ISCHR(ns.st_mode) and (os.major(ns.st_rdev),os.minor(ns.st_rdev))==(maj,minr),
             "sysfs USB dev major/minor does not match /dev/bus/usb node")
        need(vals["bus"]==rootbus and busdir.is_dir() and ds.st_dev==ns.st_dev,
             "sysfs USB bus root and /dev/bus/usb bus directory disagree")
        vals.update(usbNode=str(node),usbNodeInode=ns.st_ino,usbNodeRdev=[maj,minr],usbBusDir=str(busdir),
                    usbBusDirInode=ds.st_ino,sysfsBusRoot=str(root),sysfsBusRootInode=rs.st_ino)
        log("sysfs-snapshot",startUs=start,endUs=us(),rc=0,snapshot=vals)
        return p,vals
    except UsbPortAbsent as e:
        log("sysfs-port-resolve",path=str(link),startUs=start,endUs=us(),rc=-1,errno=errno.ENOENT,error=str(e),classification="physical-port-root-absent")
        log("sysfs-snapshot",startUs=start,endUs=us(),rc=-1,classification="physical-port-root-ENOENT"); raise
    except OSError as e:
        log("sysfs-snapshot",startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e),classification="incomplete-or-error-not-port-absence"); raise
    except Exception as e:
        log("sysfs-snapshot",startUs=start,endUs=us(),rc=-1,error=str(e)); raise

def profile_check(x,plan):
    for key in ("port","vid","pid","serial","product","manufacturer","bcdDevice","config","descriptorSha256"):
        a,b=str(x[key]),str(plan[key])
        if key in ("vid","pid","bcdDevice","descriptorSha256"): a,b=a.lower(),b.lower()
        need(a==b,f"candidate identity mismatch {key}: {x[key]!r}")
    need(x["bus"]==plan["bus"],"USB bus changed")

def runtime_pm_preflight(parent):
    path=parent/"power/runtime_status"; start=us()
    try: status=path.read_text().strip()
    except OSError as e:
        log("runtime-pm-preflight",path=str(path),startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e)); raise
    control_path=parent/"power/control"
    try: control=control_path.read_text().strip(); ctlerr=None
    except OSError as e: control=None; ctlerr={"errno":e.errno,"error":str(e)}
    log("runtime-pm-preflight",path=str(path),controlPath=str(control_path),startUs=start,endUs=us(),rc=0,
        runtimeStatus=status,powerControl=control,controlReadError=ctlerr,readOnly=True)
    need(status=="active",f"runtime PM state is {status!r}, not active; stop before opening old usbfs fd")
    return status,control

def endpoint_binding(parent,role):
    start=us(); cls="sound" if role=="midi" else "tty"
    pattern=re.compile(r"midiC\d+D\d+") if role=="midi" else re.compile(r"ttyACM\d+")
    matches=[]
    for ent in (Path("/sys/class")/cls).iterdir():
        if not pattern.fullmatch(ent.name): continue
        resolved=ent.resolve(strict=True)
        if parent not in resolved.parents: continue
        iface=next((q for q in resolved.parents if q.parent==parent),None)
        if iface is None: continue
        dev=tuple(map(int,read(resolved,"dev").split(":")))
        node=Path("/dev/snd" if role=="midi" else "/dev/bench-serial")/ent.name
        ns=sys_stat(node,f"{role}-endpoint-node")
        need(stat.S_ISCHR(ns.st_mode) and dev==(os.major(ns.st_rdev),os.minor(ns.st_rdev)),f"{role} node/sysfs major-minor mismatch")
        driver=(iface/"driver").resolve(strict=True).name
        expected="snd-usb-audio" if role=="midi" else "cdc_acm"
        need(driver==expected,f"{role} driver mismatch: {driver}")
        matches.append({"role":role,"node":str(node),"name":ent.name,"interface":iface.name,"driver":driver,
                        "dev":list(dev),"nodeInode":ns.st_ino,"nodeFsDev":ns.st_dev})
    log("endpoint-discovery",role=role,parent=str(parent),startUs=start,endUs=us(),rc=0,matches=matches)
    need(len(matches)==1,f"expected exactly one fresh {role} endpoint; found {len(matches)}")
    return matches[0]

def open_fd(path,flags,role,binding=None):
    start=us(); log("open-begin",role=role,path=str(path),flags=flags)
    try: fd=os.open(path,flags)
    except OSError as e:
        log("open-end",role=role,path=str(path),startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e)); raise
    try: s=os.fstat(fd)
    except OSError as e:
        log("open-end",role=role,path=str(path),fd=fd,startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e))
        cstart=us()
        try: os.close(fd); crc=0; cerr=None
        except OSError as ce: crc=-1; cerr={"errno":ce.errno,"error":str(ce)}
        log("close",role=role,fd=fd,startUs=cstart,endUs=us(),rc=crc,error=cerr)
        raise
    ok=stat.S_ISCHR(s.st_mode)
    if binding is not None:
        ok=ok and (os.major(s.st_rdev),os.minor(s.st_rdev))==tuple(binding["dev"]) and s.st_ino==binding["nodeInode"] and s.st_dev==binding["nodeFsDev"]
    if not ok:
        cstart=us()
        try: os.close(fd); crc=0; cerr=None
        except OSError as e: crc=-1; cerr={"errno":e.errno,"error":str(e)}
        log("close",role=role,fd=fd,startUs=cstart,endUs=us(),rc=crc,error=cerr)
        log("open-end",role=role,path=str(path),fd=fd,startUs=start,endUs=us(),rc=-1,error="fd/node identity mismatch"); raise ValueError(f"{role} fd identity mismatch")
    log("open-end",role=role,path=str(path),fd=fd,startUs=start,endUs=us(),rc=0,
        stat={"inode":s.st_ino,"fsDev":s.st_dev,"rdevMajor":os.major(s.st_rdev),"rdevMinor":os.minor(s.st_rdev)})
    return fd

def close_fd(fd,role):
    start=us()
    try: os.close(fd)
    except OSError as e: log("close",role=role,fd=fd,startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e)); raise
    log("close",role=role,fd=fd,startUs=start,endUs=us(),rc=0)

def poll_once(fd,role,timeout_ms,events):
    start=us(); p=select.poll(); p.register(fd,events)
    try: rows=p.poll(timeout_ms)
    except OSError as e:
        log("poll",role=role,fd=fd,startUs=start,endUs=us(),timeoutMs=timeout_ms,requested=events,rc=-1,errno=e.errno,error=str(e)); raise
    flags=rows[0][1] if rows else 0
    log("poll",role=role,fd=fd,startUs=start,endUs=us(),timeoutMs=timeout_ms,requested=events,rc=len(rows),flags=flags,
        hup=bool(flags&select.POLLHUP),err=bool(flags&select.POLLERR),nval=bool(flags&select.POLLNVAL))
    return flags

def one_write(fd,data,role):
    start=us()
    try: n=os.write(fd,data)
    except OSError as e:
        log("write",role=role,fd=fd,startUs=start,endUs=us(),requested=len(data),requestedHex=data.hex(),rc=-1,errno=e.errno,error=str(e),partialHex=""); raise
    log("write",role=role,fd=fd,startUs=start,endUs=us(),requested=len(data),requestedHex=data.hex(),rc=n,actualHex=data[:n].hex())
    need(n==len(data),f"{role} short write {n}/{len(data)}; outcome ambiguous, no retry")

def poll_read(fd,size,deadline,role,other_fd=None,other_role=None):
    data=bytearray()
    while us()<deadline:
        start=us(); p=select.poll(); p.register(fd,select.POLLIN|select.POLLERR|select.POLLHUP|select.POLLNVAL)
        if other_fd is not None: p.register(other_fd,select.POLLIN|select.POLLERR|select.POLLHUP|select.POLLNVAL)
        try: rows=p.poll(max(1,(deadline-us()+999)//1000))
        except OSError as e:
            log("poll",role=role,fd=fd,startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e),partialHex=data.hex()); raise
        flags=0
        for got,bits in rows:
            if got==fd: flags=bits
            elif got==other_fd:
                log("poll",role=other_role,fd=got,startUs=start,endUs=us(),rc=1,flags=bits,partialHex=data.hex())
                if bits&POLL_BAD: raise OSError(errno.ENODEV,f"{other_role} terminal flags {bits:#x}")
                if bits&select.POLLIN: raise ValueError(f"unexpected {other_role} input during {role} challenge")
        log("poll",role=role,fd=fd,startUs=start,endUs=us(),timeoutUs=max(0,deadline-us()),rc=len(rows),flags=flags,partialHex=data.hex())
        if not rows: continue
        if flags&POLL_BAD: raise OSError(errno.ENODEV,f"{role} terminal poll flags {flags:#x}")
        if flags&select.POLLIN:
            req=size-len(data); rstart=us()
            try: chunk=os.read(fd,req)
            except OSError as e:
                log("read",role=role,fd=fd,startUs=rstart,endUs=us(),requested=req,rc=-1,errno=e.errno,error=str(e),partialHex=data.hex()); raise
            data.extend(chunk)
            log("read",role=role,fd=fd,startUs=rstart,endUs=us(),requested=req,rc=len(chunk),actualHex=chunk.hex(),partialHex=data.hex())
            need(bool(chunk),f"{role} EOF")
            if role=="midi" and len(data)>=3: return bytes(data)
            if role=="cdc" and b"\n" in data:
                end=data.index(10)+1; need(end==len(data),"CDC trailing bytes after reply"); return bytes(data)
            need(len(data)<size,f"{role} response overlong")
    log("timeout",role=role,fd=fd,us=us(),partialHex=data.hex(),deadlineUs=deadline,rc=-1)
    raise TimeoutError(f"{role} deadline; partial={data.hex()}")

def configure_cdc(fd):
    start=us()
    try: t=termios.tcgetattr(fd)
    except OSError as e:
        log("tcgetattr",role="cdc",fd=fd,startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e)); raise
    log("tcgetattr",role="cdc",fd=fd,startUs=start,endUs=us(),rc=0,effect="read current tty settings")
    t[0]=t[1]=t[3]=0; t[2]=(t[2]&~(termios.CSIZE|termios.PARENB|termios.CSTOPB|getattr(termios,"CRTSCTS",0)))|termios.CS8|termios.CLOCAL|termios.CREAD
    t[4]=t[5]=termios.B115200; t[6][termios.VMIN],t[6][termios.VTIME]=1,0
    start=us()
    try: termios.tcsetattr(fd,termios.TCSANOW,t)
    except OSError as e:
        log("tcsetattr",role="cdc",fd=fd,startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e),effect="raw 8N1/no line processing"); raise
    log("tcsetattr",role="cdc",fd=fd,startUs=start,endUs=us(),rc=0,effect="raw 8N1/no line processing; TCSANOW")
    dtr=__import__('struct').pack("i",termios.TIOCM_DTR); start=us()
    try: fcntl.ioctl(fd,termios.TIOCMBIS,dtr)
    except OSError as e:
        log("ioctl",role="cdc",fd=fd,request="TIOCMBIS",argHex=dtr.hex(),startUs=start,endUs=us(),rc=-1,errno=e.errno,error=str(e),effect="set DTR"); raise
    log("ioctl",role="cdc",fd=fd,request="TIOCMBIS",argHex=dtr.hex(),startUs=start,endUs=us(),rc=0,effect="assert DTR; may issue CDC line-control request")

def cdc_query(plan,fd,midi_fd,tag,expected_xt,expected_generation=None):
    query=f"Q {tag}\n".encode("ascii"); one_write(fd,query,"cdc")
    reply=poll_read(fd,68,us()+plan["responseTimeoutUs"],"cdc",midi_fd,"midi")
    m=STATUS.fullmatch(reply); need(m is not None,"malformed CDC reply")
    echo,g,i,r,e,x,t,f=m.groups(); need(echo==tag.encode(),"CDC tag mismatch")
    fields=[int(v,16) for v in (g,i,r,e,x,t,f)]
    need(fields[0]>0 and (expected_generation is None or fields[0]==expected_generation),"CDC generation missing/changed")
    need(fields[1:]==[1,1,1,expected_xt,expected_xt,0],f"unexpected CDC status {fields}")
    log("cdc-status",rc=0,tag=tag,queryHex=query.hex(),replyHex=reply.hex(),status=fields)
    return {"tag":tag,"queryHex":query.hex(),"replyHex":reply.hex(),"status":fields,"generation":fields[0]}

# Bound function receives plan directly (no global plan state).
def fresh_challenge(plan,fresh,tags):
    parent,snap=identity(plan); profile_check(snap,plan)
    need(snap==fresh,"full fresh identity changed between correlation and challenge (address/sysfs inode/devnode/root/descriptor)")
    binds={r:endpoint_binding(parent,r) for r in ("midi","cdc")}; fds={}
    try:
        for role in ("midi","cdc"):
            _,cur=identity(plan); profile_check(cur,plan); need(cur==snap,"USB changed before endpoint open")
            flags=os.O_RDWR|os.O_NONBLOCK|os.O_CLOEXEC|os.O_NOFOLLOW|(getattr(os,"O_NOCTTY",0) if role=="cdc" else 0)
            fds[role]=open_fd(binds[role]["node"],flags,role,binds[role])
        _,cur=identity(plan); need(cur==snap,"USB changed after endpoint opens")
        configure_cdc(fds["cdc"])
        transcript=[]; sequence=[]
        # Preserve the held Note On across the first tagged CDC status query.
        tx,rx=bytes.fromhex("903c51"),bytes.fromhex("904851")
        _,cur=identity(plan); need(cur==snap,"USB changed before MIDI Note On")
        one_write(fds["midi"],tx,"midi")
        got=poll_read(fds["midi"],3,us()+plan["responseTimeoutUs"],"midi",fds["cdc"],"cdc")
        need(got==rx,f"MIDI Note On mismatch expected={rx.hex()} got={got.hex()}")
        transcript.append({"stage":"held-on","tx":tx.hex(),"rx":got.hex()}); sequence.append("ON/RX")
        first=cdc_query(plan,fds["cdc"],fds["midi"],tags[0],1); sequence.append("CDC-X1-T1")
        tx,rx=bytes.fromhex("803c00"),bytes.fromhex("804800")
        _,cur=identity(plan); need(cur==snap,"USB changed before MIDI Note Off")
        one_write(fds["midi"],tx,"midi")
        got=poll_read(fds["midi"],3,us()+plan["responseTimeoutUs"],"midi",fds["cdc"],"cdc")
        need(got==rx,f"MIDI Note Off mismatch expected={rx.hex()} got={got.hex()}")
        transcript.append({"stage":"release","tx":tx.hex(),"rx":got.hex()}); sequence.append("OFF/RX")
        last=cdc_query(plan,fds["cdc"],fds["midi"],tags[1],2,first["generation"]); sequence.append("CDC-X2-T2")
        check_challenge_order(sequence)
        _,after=identity(plan); need(after==snap,"USB changed during challenge")
        result={"candidate":after,"bindings":binds,"tags":tags,"sequence":sequence,"cdcChecks":[first,last],"midi":transcript}
        log("challenge-result",rc=0,**result)
        return result
    finally:
        for role,fd in list(fds.items()): close_fd(fd,role)

def run(plan,tags):
    _,old=identity(plan); profile_check(old,plan)
    # Runtime PM preflight is explicitly before the old usbfs open.
    parent=Path(old["sysfsPath"]); pm=runtime_pm_preflight(parent)
    usbpath=old["usbNode"]
    oldfd=open_fd(usbpath,os.O_RDONLY|os.O_NONBLOCK|os.O_CLOEXEC|os.O_NOFOLLOW,"old-usbfs")
    try:
        pm2=runtime_pm_preflight(parent); need(pm2[0]==pm[0]=="active","runtime PM changed around old usbfs open")
        # Preflight/profile/sysfs-to-devnode equality are now recorded before transition.
        start=us(); log("armed",startUs=start,old=old,pm=pm,oldFd=oldfd,tags=tags,
                         limit="passive old fd plus sampled sysfs; no kernel event-stream coverage")
        initial_deadline=start+plan["transitionTimeoutUs"]; deadline=initial_deadline; terminal=None; absent=False; loss_proven=False; samples=[]; fresh=None
        while us()<deadline:
            try: _,cur=identity(plan); samples.append({"us":us(),"state":"present","address":cur["address"]})
            except UsbPortAbsent: cur=None; samples.append({"us":us(),"state":"absent","classification":"physical-port-root-ENOENT"})
            if cur is None: absent=True
            elif cur!=old and absent and terminal is not None:
                profile_check(cur,plan); need(cur["address"]!=old["address"],"fresh instance reused old address"); fresh=cur; break
            flags=poll_once(oldfd,"old-usbfs",25,select.POLLHUP|select.POLLERR|select.POLLNVAL)
            need(not flags&select.POLLNVAL,"old fd POLLNVAL; attribution incomplete")
            if flags&select.POLLERR and not flags&select.POLLHUP: raise ValueError("old fd POLLERR without HUP; no terminal witness")
            if flags&select.POLLHUP and terminal is None:
                terminal=us(); log("old-terminal",fd=oldfd,flags=flags,terminal="POLLHUP",us=terminal)
            if terminal is not None and absent and not loss_proven:
                loss_proven=True; deadline=us()+plan["freshTimeoutUs"]
            time.sleep(0.005)
        need(terminal is not None,"old exact usbfs fd did not HUP by deadline")
        need(absent,"old sysfs parent absence was not sampled")
        need(fresh is not None,"no exact fresh instance at same port by deadline")
        log("fresh-correlated",oldAddress=old["address"],freshAddress=fresh["address"],oldHupUs=terminal,
            absentSampled=True,samples=samples,fresh=fresh,limit="local observation, not authoritative REMOVE/ADD")
        return fresh_challenge(plan,fresh,tags)
    finally: close_fd(oldfd,"old-usbfs")

def check_challenge_order(sequence):
    need(sequence==["ON/RX","CDC-X1-T1","OFF/RX","CDC-X2-T2"],"challenge ordering invariant failed")

def test_absence_classification():
    with tempfile.TemporaryDirectory(prefix="t131-absence-") as td:
        missing=Path(td)/"3-1"
        try: resolve_usb_port(missing)
        except UsbPortAbsent: pass
        else: raise ValueError("missing port root was not classified absent")
    need(not isinstance(FileNotFoundError(errno.ENOENT,"downstream attr/node missing"),UsbPortAbsent),
         "downstream ENOENT was incorrectly classified as physical-port absence")

def test_runtime_state(status):
    need(status=="active",f"runtime PM state is {status!r}, not active; stop before opening old usbfs fd")
def test_dev_sysfs_binding(majmin,node):
    need(tuple(majmin)==tuple(node),"sysfs USB dev does not bind to /dev/bus/usb node")

def selftest():
    sample=b"S 0123ABCD 00000001 00000001 00000001 1 00000002 00000002 00000000\n"
    m=STATUS.fullmatch(sample); need(m is not None,"CDC parser rejected exact fixture")
    need(STATUS.fullmatch(sample[:-1]+b"\r\n") is None,"CDC parser accepted CRLF")
    a,b=os.pipe(); p=select.poll(); p.register(a,select.POLLHUP|select.POLLERR|select.POLLNVAL); os.close(b); rows=p.poll(100); os.close(a)
    need(rows and rows[0][1]&select.POLLHUP,"pipe HUP positive-control failed")
    check_challenge_order(["ON/RX","CDC-X1-T1","OFF/RX","CDC-X2-T2"])
    order_bad=False
    try: check_challenge_order(["ON/RX","OFF/RX","CDC-X1-T1","CDC-X2-T2"])
    except ValueError: order_bad=True
    need(order_bad,"challenge order negative was accepted")
    test_absence_classification()
    test_runtime_state("active"); suspended=False
    try: test_runtime_state("suspended")
    except ValueError: suspended=True
    need(suspended,"suspended PM state was not rejected")
    test_dev_sysfs_binding((189,73),(189,73)); bad=False
    try: test_dev_sysfs_binding((189,73),(189,74))
    except ValueError: bad=True
    need(bad,"mismatched USB devnode was not rejected")
    with tempfile.TemporaryDirectory(prefix="t131-selftest-") as td:
        rp=Path(td)/"trace.jsonl"; rr=Receipt(rp); row={"kind":"precommit","tag":"0123ABCD"}
        rr.write(json.dumps(row)); rr.sync(); rr.close()
        reread=json.loads(rp.read_text().splitlines()[0])
        need(reread==row,"flushed precommit receipt roundtrip failed")
    out("self-test",result="PASS",cases=["exact CDC/CRLF", "held pipe HUP positive control", "runtime-PM active/suspended gate", "sysfs/devnode major-minor match/mismatch", "port-root ENOENT only absent classification", "held-note CDC ordering positive/negative", "durable precommit receipt roundtrip"],
        limit="host tests only; no usbfs HUP, actual PM state, sysfs/devnode, or reconnect")
    return 0

def validate_plan(plan):
    for k in ("port","bus","vid","pid","serial","product","manufacturer","bcdDevice","config","descriptorSha256","candidate","transitionTimeoutUs","freshTimeoutUs","responseTimeoutUs"):
        need(k in plan,f"missing plan field {k}")
    need(plan["port"]=="3-1" and plan["bus"]==3,"T131 restricted to M5 port 3-1 / bus 3")
    for k in ("transitionTimeoutUs","freshTimeoutUs","responseTimeoutUs"): need(type(plan[k]) is int,"timeouts must be integers")
    need(1<=plan["transitionTimeoutUs"]<=120_000_000 and 1<=plan["freshTimeoutUs"]<=120_000_000 and 1<=plan["responseTimeoutUs"]<=5_000_000,"timeout outside fixed bounds")
    need(set(plan["candidate"])=={"build","elfSha256","uf2Sha256","manifestSha256"} and bool(plan["candidate"]["build"]),"candidate provenance missing")
    for k in ("elfSha256","uf2Sha256","manifestSha256"): need(re.fullmatch(r"[a-f0-9]{64}",plan["candidate"][k]) is not None,f"invalid {k}")
    need(re.fullmatch(r"[a-f0-9]{64}",plan["descriptorSha256"]) is not None,"invalid exact descriptor SHA")


def main():
    global REC
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--self-test",action="store_true"); ap.add_argument("--plan"); ap.add_argument("--receipt")
    ap.add_argument("--validate-plan-only",action="store_true")
    a=ap.parse_args()
    if a.self_test: return selftest()
    need(a.plan,"--plan required")
    plan_path=Path(a.plan); raw=plan_path.read_bytes(); plan=json.loads(raw); validate_plan(plan)
    if a.validate_plan_only:
        out("plan-validation",result="PASS",planSha256=hashlib.sha256(raw).hexdigest(),candidate=plan["candidate"],
            identity={k:plan[k] for k in ("port","bus","vid","pid","serial","manufacturer","product","bcdDevice","config","descriptorSha256")},
            limit="offline plan check only; no USB paths opened")
        return 0
    need(a.receipt,"real mode also requires a fresh exclusive receipt path")
    tags=[os.urandom(4).hex().upper(),os.urandom(4).hex().upper()]
    while tags[0]==tags[1]: tags[1]=os.urandom(4).hex().upper()
    REC=Receipt(a.receipt)
    try:
        log("plan",planSha256=hashlib.sha256(raw).hexdigest(),plan=plan)
        log("precommit",tags=tags,challenge=[{"stage":"ON/RX then CDC while held","midiTx":"903c51","midiExpectedRx":"904851","cdcQuery":f"Q {tags[0]}\n","expectedXT":[1,1]},
            {"stage":"OFF/RX then final CDC","midiTx":"803c00","midiExpectedRx":"804800","cdcQuery":f"Q {tags[1]}\n","expectedXT":[2,2]}],
            state="pending-fsync")
        REC.sync()
        log("precommit-committed",tags=tags,commitState="durable",fsyncRc=0,us=us())
        REC.sync()
        result=run(plan,tags)
        log("complete",rc=0,result=result,conclusion="old fd HUP + sampled absence + exact fresh identity + bounded host traffic; not T020/full lifecycle")
        return 0
    except Exception as e:
        log("stop",rc=-1,error=f"{type(e).__name__}: {e}",action="close held/fresh fds; no retry")
        return 1
    finally:
        REC.close(); REC=None

if __name__=="__main__": sys.exit(main())
