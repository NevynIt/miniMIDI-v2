#!/usr/bin/env python3
"""T091 host/config/observer plumbing. Offline CLI only; no boot/stage/device dispatch."""
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import re
import selectors
import signal
import stat
import subprocess
import sys
import time

T087="2d923fb2ddf66d6fd41b45f127ab1748f11c1402e7745a2be022b9ac2f370d34"
T090="64824a737427f70f0cf025b4b4442213a4f8be96282f4e3b36be252b63a9591b"
T064="33d56d2bf91a1e1c997ca2e4532556ea9206c37b04e0dc0f8cdb312575fa0438"
T064_PARENT="8b6293f10546beaba3fa889aea9c75ec2332e0da214c9896cea3c874c3f11edc"
ALSA_STOCK="ea7c6cedb7da16ba51a0fea3e960416a2240e29c1f5d42e475c1dfcd19eb74ee"
CUTOFF_ACTIVE=420000
CUTOFF_ALL=2000000
EXPECTED="rp2040.sram"
OPENOCD="/usr/bin/openocd"
STOCK_CONFIG_TOP="/usr/share/alsa"
PHASES=("idle-before-open","prepared-before-start","active-after-read")
SWD_WARNING="Warn : Could not determine executable path, using configured BINDIR."

def need(x,e):
    if not x: raise ValueError(e)
def us(): return time.monotonic_ns()//1000
def sha(x): return hashlib.sha256(x).hexdigest()
def pin(p,s):
    b=Path(p).read_bytes()
    need(sha(b)==s,f"wrong fixed SHA-256 {p}")
    return b
def load_exact(p,s,name):
    p=Path(p)
    g=dict(__name__=name,__file__=str(p))
    exec(compile(pin(p,s),str(p),"exec"),g)
    return g

class Config:
    """Narrow allowed stock file graph; any different/site config is a stop.
    root argument exists for file-only synthetic test fixture, never for native.
    """
    dropdirs=("/var/lib/alsa/conf.d","/usr/etc/alsa/conf.d","/etc/alsa/conf.d","/usr/share/alsa/alsa.conf.d")
    droppaths=("/etc/asound.conf","/usr/etc/asound.conf")
    def __init__(self,env,root="/",path_home=None,pw_home=None):
        self.root=Path(root)
        self.env=env
        self.home=path_home
        self.pw_home=pw_home
    def resolve(self,absname):
        p=Path(absname)
        need(p.is_absolute() and ".." not in p.parts,"unreviewed ALSA config path")
        return self.root.joinpath(*p.parts[1:])
    def inspect(self):
        env=self.env
        overrides=sorted(k for k in env if k.startswith(("ALSA_","LD_")) or k in ("XDG_CONFIG_HOME","LIBASOUND_THREAD_SAFE"))
        need(not overrides,f"unreviewed ALSA/loader env override: {overrides}")
        home=env.get("HOME")
        need(isinstance(home,str) and Path(home).is_absolute() and ".." not in Path(home).parts
             and home==self.home==self.pw_home and home!="/","unknown effective ALSA home path")
        main=self.resolve(STOCK_CONFIG_TOP+"/alsa.conf")
        need(main.resolve(strict=True)==main and stat.S_ISREG(main.lstat().st_mode),
             "stock config root alias or missing file")
        before=main.stat()
        b=pin(main,ALSA_STOCK)
        after=main.stat()
        st=lambda z:(z.st_dev,z.st_ino,z.st_size,z.st_mtime_ns,z.st_ctime_ns)
        need(st(before)==st(after),"changed stock config while reading")
        # This exact root's global load hook only touches the listed sites.
        # The numeric explicit hw args never dispatch card-specific/plugin
        # aliases. Do not process a single unreviewed .conf/include/hook.
        nodes={}
        for path in self.dropdirs+self.droppaths+(home+"/.asoundrc",home+"/.config/alsa/asoundrc"):
            p=self.resolve(path)
            # Refuse a dangling or unexpected symlink even when .exists is false.
            need(p.resolve(strict=False)==p,f"unreviewed ALSA override alias at {path}")
            try: s=p.lstat()
            except FileNotFoundError:
                # A non-directory or unreadable ancestor is not absence.
                nodes[path]="absent"
                continue
            need(path in self.dropdirs and stat.S_ISDIR(s.st_mode),f"site/user config exists: {path}")
            with os.scandir(p) as ents:
                need(next(ents,None) is None,f"nonempty ALSA drop-in dir: {path}")
            nodes[path]=("empty",s.st_dev,s.st_ino,s.st_mtime_ns,s.st_ctime_ns)
        return dict(root=STOCK_CONFIG_TOP+"/alsa.conf",sha256=sha(b),rootStat=st(after),home=home,absentOrEmpty=nodes)

def actual_config():
    import pwd
    return Config(os.environ,path_home=str(Path.home()),pw_home=pwd.getpwuid(os.getuid()).pw_dir)

def elf_inputs(root):
    root=Path(root)
    plan=json.loads(pin(root/"T090-p1d2-plan.json",T090))
    run=load_exact(root/"t087-alsa-runner.py",T087,"t087_exact")
    stock=load_exact(root/"t064-collect-t066-v2.py",T064,"t064_exact")
    tc=load_exact(root/"t064-t066-parent.py",T064_PARENT,"t064_parent_exact")
    need(plan["readPlan"]["maxReadChildren"]==3 and plan["readPlan"]["totalMaxBytes"]==dict(noAttempt=1532,attempt=2628) and
         plan["hostPlanningBounds"]["activeHardMaxUs"]==CUTOFF_ACTIVE and
         plan["hostPlanningBounds"]["overallHardMaxUs"]==CUTOFF_ALL,"incorrect exact limits")
    return plan,run,stock,tc

def stock_alsa(core,config,admitted,arm_ack,emit,open_admit=None):
    """Creates guard for later reviewed worker, no initialization until called."""
    class Bound(core["StockAlsa"]):
        def __init__(self):
            super().__init__()
            if hasattr(config,"lib"):
                need(self.lib._handle==config.lib._handle,"resolver differs from PCM library")
            top=self.lib.snd_config_topdir
            top.argtypes=[]; top.restype=C.c_char_p
            typ=self.lib.snd_pcm_type
            typ.argtypes=[C.c_void_p]; typ.restype=C.c_int
            need(top()==b"/usr/share/alsa","wrong runtime stock ALSA config topdir")
        def open(self,hw):
            need(config.inspect()==admitted,"effective config drift before one snd_pcm_open")
            need(open_admit is not None,"missing passive numeric-card open guard")
            open_admit(hw)
            return super().open(hw)
        def identity(self,h):
            typ=self.call("snd_pcm_type",lambda:self.lib.snd_pcm_type(h))
            need(typ==0,"returned handle type is not SND_PCM_TYPE_HW")
            return super().identity(h)  # executed before hw_params
        def start(self,h):
            deadline=arm_ack()
            need(us()<deadline,"no still-valid hard watchdog before START")
            return super().start(h)
    return Bound()

def arm_child(event_fd,ack_fd,now=us):
    t=now()
    os.write(event_fd,b"ARM\n")
    with selectors.DefaultSelector() as sel:
        sel.register(ack_fd,selectors.EVENT_READ)
        need(bool(sel.select(0.025)),"watchdog ARM ack missing")
        b=os.read(ack_fd,32)
    need(re.fullmatch(rb"[0-9]{1,24}\n",b) and 0<=now()-t<25000,"watchdog ACK invalid/late")
    d=int(b)
    need(0<d-now()<=CUTOFF_ACTIVE,"watchdog ACK expired/outside hard active policy")
    return d

def supervise(argv,root,emit,*,total=CUTOFF_ALL,active=CUTOFF_ACTIVE):
    """Watchdog process never owns any target/PCM FD. Worker exec exactly once.
    Fake tests use reduced limits; later native requires exact plan constants.
    """
    need(0<active<total,"invalid hard cutoffs")
    r,w=os.pipe(); a,b=os.pipe()
    os.set_blocking(b,False)
    wall=us()
    out,err=(Path(root)/k for k in ("worker.jsonl","worker.stderr"))
    p=None
    armed=None
    cut=None
    rc=None
    eventbuf=b""
    flush_err=None
    events=[]
    try:
        # Worker and its children stay in this single dedicated process group.
        with out.open("xb") as f,err.open("xb") as g:
            p=subprocess.Popen([*argv,str(w),str(a)],stdout=f,stderr=g,pass_fds=(w,a),start_new_session=True)
        os.close(w); w=None
        os.close(a); a=None
        events.append(("worker-launched",dict(pid=p.pid,startUs=wall,outerDeadlineUs=wall+total)))
        with selectors.DefaultSelector() as sel:
            sel.register(r,selectors.EVENT_READ)
            while True:
                cap=min(wall+total,armed if armed is not None else wall+total)
                now=us()
                if now>=cap:
                    cut="active-cutoff" if armed is not None and cap==armed else "outer-cutoff"
                    break
                got=sel.select(min((cap-now)/1e6,0.01))
                if got:
                    chunk=os.read(r,16)
                    if not chunk: sel.unregister(r)
                    else:
                        eventbuf+=chunk
                        if eventbuf!=b"ARM\n" and not b"ARM\n".startswith(eventbuf):
                            cut="invalid-worker-watchdog-protocol"; break
                        if eventbuf==b"ARM\n":
                            eventbuf=b""
                            if armed is not None:
                                cut="duplicate-active-arm"; break
                            now=us()
                            if now+active>=wall+total:
                                cut="insufficient-outer-envelope-before-ARM"; break
                            armed=now+active
                            try: os.write(b,f"{armed}\n".encode())
                            except OSError:
                                cut="ARM-ack-write-failed"; break
                            events.append(("active-armed-before-START",dict(us=now,activeDeadlineUs=armed)))
                rc=p.poll()
                if rc is not None:
                    if us()>=min(wall+total,armed if armed is not None else wall+total):
                        cut="worker-status-after-cutoff"
                    break
    except (OSError,ValueError,TypeError) as e:
        cut=f"watchdog-fault:{type(e).__name__}:{e}"
    finally:
        if p is not None and (cut is not None or rc is None):
            try: os.killpg(p.pid,signal.SIGKILL)
            except OSError as e: flush_err=str(e)
            try: rc=p.wait(timeout=.10)
            except subprocess.TimeoutExpired: rc=None
        for fd in (r,w,a,b):
            if fd is not None: os.close(fd)
    # A worker may have died before reaping an owned child. Never let it
    # continue against the bench; a surviving process group is a cutoff.
    if p is not None and cut is None:
        try:
            os.killpg(p.pid,0)
        except ProcessLookupError:
            pass
        except OSError as e:
            cut="owned-group-status-unknown"; flush_err=str(e)
        else:
            cut="owned-group-remained"
            try: os.killpg(p.pid,signal.SIGKILL)
            except OSError as e: flush_err=str(e)
    doc=dict(exitCode=rc,cutoff=cut,armObserved=armed is not None,activeDeadlineUs=armed,
             elapsedUs=us()-wall,killError=flush_err,cleanupUnproven=cut is not None or rc!=0)
    # No external output writes in the watchdog while the worker is running.
    for kind,row in events: emit(kind,**row)
    emit("watchdog",**doc)
    return doc

def lookup_budget(plan,phase):
    need(phase in PHASES,"not an approved station")
    return plan["hostPlanningBounds"][{"idle-before-open":"childIdleMaxUs",
        "prepared-before-start":"childPreparedMaxUs","active-after-read":"childActiveMaxUs"}[phase]]

class ChildBudget:
    def __init__(self,plan):
        self.p=plan["readPlan"]; self.i=0; self.used=0
    def next(self,phase):
        need(self.i<len(PHASES) and PHASES[self.i]==phase,"duplicate or out-of-order stock MEM-AP child")
        self.i+=1
        limit=self.p["perChildMaxBytes"][("idleAttempt","prepared","runningPost")[self.i-1]]
        self.used+=limit # charge worst-case before init, never refund on failure
        need(self.i<=3 and self.used<=2628,"exceeded exact SRAM/child allowance")
        return limit

def body_for(plan,phase,shell_base,scope_tcl):
    rr=plan["readPlan"]; footer=rr["footerGuard"]
    ws=rr["idlePrefix"] if phase==PHASES[0] else rr["preparedAndRunningPost"]
    need(phase in PHASES and ws[:2]==footer and [x["name"] for x in footer]==["owner","cookie"],"wrong selected plan station")
    lines=[shell_base,scope_tcl,"t064_scope before-init","init","t064_scope after-init"]
    def do(w,k):
        n=w["name"].replace("-","_")
        cmd=w["literal"]
        need(re.fullmatch(r"rp2040.sram read_memory 0x2000[0-9a-f]{4} 32 [1-9][0-9]*",cmd) and
             cmd.endswith(f" 32 {w['count']}"),"not exact literal read")
        v=f"{n}_{k}"
        lines.append(f"t064_scope {k}_{n}")
        lines.append(f"set {v} [{cmd}]")
        lines.append(f'echo "T091_WORDS {k} {n} {w["address"]} {w["count"]} [clock microseconds] ${v}"')
        lines.append(f'if {{[llength ${v}] != {w["count"]}}} {{error "short SRAM read"}}')
        if n=="owner":
            lines.append(f'if {{[lindex ${v} 0] != 0x20001478}} {{error "wrong fixed owner value"}}')
        if n=="cookie":
            lines.append(f'if {{[lindex ${v} 0] == 0 && [lindex ${v} 1] == 0}} {{error "zero boot witness"}}')
            if k!=1:
                lines.append(f'if {{${v} ne $cookie_1}} {{error "boot witness drift"}}')
    for k in (1,2):
        for w in ws: do(w,k)
        if phase==PHASES[0]:
            v=f"PDW1_B2_FC0_phase_fault_counts_prefix_{k}"
            lines.append(f'if {{[lindex ${v} 0] != 0x31574450 || [lindex ${v} 1] != 1}} {{error "wrong PDW1 marker/version"}}')
            if k==1:
                lines.append(f'set extra [expr {{[lindex ${v} 37] != 0 || [lindex ${v} 38] != 0}}]')
                lines.append(f'if {{!$extra && ([lindex ${v} 36] != 0 || [lindex ${v} 42] != 0)}} {{error "ambiguous PDW1 prefix"}}')
            else:
                lines.append(f'if {{${v} ne $PDW1_B2_FC0_phase_fault_counts_prefix_1}} {{error "idle prefix drift; no expansion"}}')
            lines.append("if {$extra} {")
            do(rr["idleAttemptTail"],k)
            lines.append("}")
    for w in footer: do(w,3)
    lines+=['echo "T091_CHILD_DONE"',"shutdown",""]
    return "\n".join(lines)

class StockChild:
    """Bounded real component for later reviewed boot/scope; no CLI calls it now."""
    def __init__(self,plan,stock,parent,binding,work,emit,decode,post_deadline=lambda:None):
        self.plan=plan; self.stock=stock; self.parent=parent; self.binding=binding
        self.use=ChildBudget(plan); self.work=Path(work); self.emit=emit; self.decode=decode; self.post_deadline=post_deadline
        need(all(sha(Path(p).read_bytes())==s for p,s in stock["STOCK"].items()),"wrong stock executable/config")
        # T064 scope code consumes only checked integers/profile-specific strings.
        for r in binding.values():
            need(all(type(r[k]) is int and r[k]>0 for k in ("sysDev","sysInode","usbfsDev","usbfsInode")),"invalid passive numeric IDs")
            f=r["fields"]; v=int(f["devnum"])
            need(0<v<128 and str(v)==f["devnum"] and f["bConfigurationValue"]=="1" and
                 r["usbfsPath"]==f"/dev/bus/usb/003/{v:03d}" and r["rdev"]==f["dev"]==f"189:{255+v}",
                 "unsafe child guard input")
    def anchor(self,phase):
        limit=self.use.next(phase)
        cfg=body_for(self.plan,phase,self.stock["TARGET_TCL"],self.parent["scope_tcl"](self.binding))
        cf=self.work/f"{phase}.cfg"; raw=self.work/f"{phase}.raw"
        with cf.open("x") as f: f.write(cfg)
        argv=[OPENOCD,"-f",str(cf)]
        st=us()
        deadline=lookup_budget(self.plan,phase)
        if phase==PHASES[2]:
            stop=self.post_deadline()
            if stop is not None:
                deadline=min(deadline,stop-st)
        need(deadline>0,"post-read scope expires before MEM-AP attach")
        self.emit("child-start",phase=phase,startUs=st,argv=argv,actualConfigSHA256=sha(cfg.encode()),
                  config=str(cf),raw=str(raw),limitBytes=limit,limitUs=deadline)
        with raw.open("xb") as f:
            p=subprocess.Popen(argv,cwd=self.work,stdout=f,stderr=subprocess.STDOUT) # inherits worker PGID
            try: rc=p.wait(timeout=max(0,(deadline-(us()-st))/1e6))
            except subprocess.TimeoutExpired:
                p.kill()
                try: p.wait(timeout=.02)
                except subprocess.TimeoutExpired: pass
                self.emit("child-end",phase=phase,endUs=us(),timeout=True,rc=p.poll(),raw=str(raw))
                if p.poll() is None:
                    # Do not execute more APIs in this process while its
                    # owned timed-out child has not been reaped. Supervisor
                    # detects the exited worker and kills the owned PGID.
                    os._exit(124)
                raise ValueError("stock child timeout; no more SRAM/PCM read")
        en=us()
        with raw.open("rb") as f: buf=f.read(32769)
        complete=len(buf)<=32768
        self.emit("child-end",phase=phase,endUs=en,timeout=False,rc=rc,raw=str(raw),
                  sha256=sha(buf) if complete else None,bytes=raw.stat().st_size,truncatedRead=not complete)
        need(rc==0 and 0<=en-st<deadline and complete,"bad or unbounded stock child result")
        return self.decode(self.plan,phase,buf,limit)


class CHomeConfig:
    names=(b"~/.asoundrc",b"~/.config/alsa/asoundrc")
    def __init__(self,lib,env=None):
        self.lib=lib; self.env=os.environ if env is None else env
        cl=C.CDLL(None)
        self.getenv=cl.getenv; self.getenv.argtypes=[C.c_char_p]; self.getenv.restype=C.c_char_p
        self.free=cl.free; self.free.argtypes=[C.c_void_p]; self.free.restype=None
        self.expand=lib.snd_user_file
        self.expand.argtypes=[C.c_char_p,C.POINTER(C.c_void_p)]; self.expand.restype=C.c_int
    @staticmethod
    def pathstat(p,may_missing):
        cur=Path("/")
        last=cur.lstat()
        for i,k in enumerate(p.parts[1:]):
            need(stat.S_ISDIR(last.st_mode),f"non-directory config ancestor: {cur}")
            # Searchability is needed to interpret ENOENT on a projected path.
            need(os.access(cur,os.X_OK,effective_ids=True),f"unsearchable config ancestor: {cur}")
            cur=cur/k
            try: last=cur.lstat()
            except FileNotFoundError:
                if may_missing: return None
                raise
            need(not stat.S_ISLNK(last.st_mode),f"alias in ALSA config path: {cur}")
        return last
    def inspect(self):
        env=self.env
        overrides=sorted(k for k in env if k.startswith(("ALSA_","LD_")) or k in ("XDG_CONFIG_HOME","LIBASOUND_THREAD_SAFE"))
        need(not overrides and self.getenv(b"XDG_CONFIG_HOME") is None,"unreviewed ALSA/loader env override")
        b=self.getenv(b"HOME")
        need(b and b.startswith(b"/") and b!=b"/" and os.fsencode(env.get("HOME",""))==b,
             "missing/different C HOME")
        home=os.fsdecode(b)
        path=Path(home)
        need(str(path)==home and ".." not in path.parts and not home.startswith("//")
             and stat.S_ISDIR(self.pathstat(path,False).st_mode),"noncanonical C HOME")
        expansions=[]
        for lit in self.names:
            value=C.c_void_p()
            rc=self.expand(lit,C.byref(value))
            try: out=C.string_at(value) if value else None
            finally:
                if value: self.free(value)
            need(rc==0 and out==b+lit[1:],f"unexpected snd_user_file result rc={rc}: {lit!r}")
            expansions.append(dict(literal=lit.decode("ascii"),rc=rc,pathHex=out.hex()))
        main=Path(STOCK_CONFIG_TOP)/"alsa.conf"
        st=lambda z:(z.st_dev,z.st_ino,z.st_size,z.st_mtime_ns,z.st_ctime_ns)
        start=self.pathstat(main,False)
        need(stat.S_ISREG(start.st_mode),"stock ALSA root isn't regular")
        data=pin(main,ALSA_STOCK)
        need(len(data)==10117 and st(start)==st(self.pathstat(main,False)),"stock root drift")
        nodes={}
        paths=Config.dropdirs+Config.droppaths+tuple(os.fsdecode(bytes.fromhex(r["pathHex"])) for r in expansions)
        for t in paths:
            p=Path(t); q=self.pathstat(p,True)
            if q is None:
                nodes[t]="absent"; continue
            need(t in Config.dropdirs and stat.S_ISDIR(q.st_mode),f"unreviewed site/user config: {t}")
            with os.scandir(p) as ents: need(next(ents,None) is None,f"nonempty ALSA drop-in dir: {t}")
            need(st(q)==st(self.pathstat(p,False)),f"changed ALSA config directory: {t}")
            nodes[t]=("empty",*st(q))
        need(b==self.getenv(b"HOME"),"C HOME drift")
        return dict(root=str(main),sha256=sha(data),rootStat=st(start),home=home,
                    expansions=expansions,absentOrEmpty=nodes)

def preflight_for_later(roots,emit,arm_ack=None,open_admit=None):
    """No device access; called only inside a later separately released worker."""
    plan,core,stock,parent=elf_inputs(roots)
    lib=C.CDLL("libasound.so.2")
    cfg=CHomeConfig(lib)
    admitted=cfg.inspect()
    # Resolve exact runtime+topdir+returned-type symbol, no config load,
    # snd_pcm_type call, graph hooks or card discovery.
    def impossible(): raise ValueError("preflight cannot authorize START")
    pcm=stock_alsa(core,cfg,admitted,arm_ack or impossible,emit,open_admit)
    for p,s in stock["STOCK"].items(): pin(p,s)
    emit("nondevice-preflight",effectiveConfig=admitted,libasound="1.2.8",
         returnedTypeSymbol="snd_pcm_type",deviceOpened=False,stockSWDPins=stock["STOCK"])
    return plan,core,stock,parent,cfg,admitted,pcm

def invoke_t087(plan,core,binding,pcm,scope,emit,*,reserve,
                origin="offline-model-only",now=us):
    need(type(reserve) is int and reserve>=1536,"unqualified conservative burst reserve")
    b={k:plan["hostPlanningBounds"][k] for k in ("prepareUs","idleUs","preparedUs","readyUs",
                                               "readUs","postUs","finishUs","guardFrames")}
    b["guardFrames"]=reserve
    need(sum(b[k] for k in ("readyUs","readUs","postUs","finishUs"))==CUTOFF_ACTIVE,"unexpected active envelope")
    return core["run"](dict(origin=origin,binding=binding,budgets=b,candidate=plan["build"],
                            maxReadChildren=3,maxReadBytes=2628,hardActiveUs=CUTOFF_ACTIVE,hardOuterUs=CUTOFF_ALL),
                       pcm,scope,emit,now=now)

def main():
    if len(sys.argv)==2 and sys.argv[1]=="--audit-files":
        roots=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
        p,_,_,_=elf_inputs(roots)
        print(json.dumps(dict(mode="offline-file-only",planSHA256=T090,readPlan=p["readPlan"]["totalMaxBytes"],
             activeHardUs=CUTOFF_ACTIVE,overallHardUs=CUTOFF_ALL,nativeDispatch=False)))
        return 0
    sys.exit("T091 offline only: no reviewed live boot, decoder/admission and device dispatch.")

if __name__=="__main__":
    sys.exit(main())
