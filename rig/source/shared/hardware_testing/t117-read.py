#!/usr/bin/env python3
"""T117 one fixed 96-byte SRAM set; classify retained fields, no target stimulus."""
import json,os,subprocess,re,sys
from pathlib import Path
H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
D=H/"T117-native"
MAP=((0x20002440,1),(0x200018f8,2),(0x20001660,1),(0x20001678,3),
     (0x20001690,6),(0x20001750,5),(0x20001770,6))
COOKIE=(0xee428528,0x1fba5fdc)
T115="a0883325c90f0ad4f9cf7f660c9badddc4088bd9bfcdb432a0fa641067dc0015"

def need(ok,msg):
    if not ok: raise ValueError(msg)
def inputs():
    import hashlib
    path=H/"t115-read.py"
    src=path.read_bytes()
    need(hashlib.sha256(src).hexdigest()==T115,"wrong checked T115 source")
    s=dict(__name__="t117_import",__file__=str(path))
    exec(compile(src,str(path),"exec"),s)
    m,n,q,a,w=s["inputs"]()
    previous=json.loads(s["pin"](H/"T115-native/decoded.json",
                      "eac869614f943889373e16bb40bbccdde3f875f6cf09c886e6b148f0cb629464"))
    prior=json.loads(s["pin"](H/"T115-native/inventory-after.json",
                      "d8a2efaebf2513ca7da434556195e4d74125e38f9787a4b6bf37749657117df0"))
    need(prior["expected"] is True and prior["first"]==prior["second"]==q
         and previous["owner"]=="0x20001478" and previous["currentCookie"]==f"{COOKIE[1]:08x}{COOKIE[0]:08x}"
         and tuple(previous["pdw"][k] for k in ("phase","fault","attempts","verified","oldTicket","oldEpoch"))==
             ("WD_BLOCKED","WD_CROSSING",0,0,1,1),"T115 cannot anchor this exact held record")
    f=w["withdrawal"]["fields"]; g=w["nested"]["wd_sample"]["member_offsets_relative_to_sample"]
    need(f["before"]["offset"]==248 and f["blocked"]["offset"]==472
         and [g[k]["offset"] for k in ("abort_req","abort_done","ep_ctrl","bank_ctrl","buf_status",
                                     "nvic_pending","config","setup","flags","us")]==[0,4,8,12,16,32,36,40,44,48]
         and sum(c for _,c in MAP)==24,"wrong exact T088 SRAM member mapping")
    return s,m,n,q

def program(s,m,n,q):
    # Reuse only the T115 configuration + passive guard + init prefix.
    marker="t064_scope after-init\n"
    old=s["program"](m,n,q)
    head,tail=old.split(marker,1)
    need("rp2040.sram read_memory" not in head and head.splitlines().count("init")==1
         and tail.startswith("t064_scope 1-0"),"not the verified mem_ap setup prefix")
    head=(head+marker).replace("T115_SCOPE","T117_SCOPE").replace("T115_INIT_BEGIN","T117_INIT_BEGIN")
    t=[head.rstrip("\n")]
    for j,(a,c) in enumerate(MAP):
        v=f"w{j}"
        t.extend([f"t064_scope s{j}",
                  f"set {v} [rp2040.sram read_memory 0x{a:08x} 32 {c}]",
                  f'echo "T117_WORDS 0x{a:08x} {c} wall_us=[clock microseconds] ${v}"',
                  f'if {{[llength ${v}] != {c}}} {{error "T117 short read at {a:#x}"}}'])
        if j==0:
            t.append('if {[lindex $w0 0] != 0x20001478} {error "T117 owner mismatch; stop"}')
        if j==1:
            t.append(f'if {{[lindex $w1 0] != {COOKIE[0]:#x} || [lindex $w1 1] != {COOKIE[1]:#x}}} '
                     '{error "T117 exact T115 cookie mismatch; stop"}')
    t+=["t064_scope before-shutdown",'echo "T117_BOUNDED_MATCH sets=1 words=24 bytes=96"',"shutdown",""]
    text="\n".join(t)
    need(text.count("rp2040.sram read_memory")==7,"wrong exact literal read count")
    return text

def classify(tag,b,c):
    def quiet(s):
        return [k for k,ok in (("matching nonzero SETUP tag",tag!=0 and s["setup"]==tag),
           ("configuration 1",s["config"]==1),("BUF_STATUS clear",s["bufStatus"]==0),
           ("USBCTRL NVIC pending clear",s["nvicPending"]==0),("queue empty",s["flags"]&4==4),
           ("no USBD stall",not s["flags"]&0x20),("BUS_QUIET",s["flags"]&0x40==0x40),
           ("CLOCK_OK",s["flags"]&0x80==0x80)) if not ok]
    def armed(s):
        return [k for k,ok in (("DCD live / USBD busy",s["flags"]&0x0b==0x09),
          ("enabled single ISO EP_CTRL",s["epCtrl"]&0xcc000000==0x84000000),
          ("EP_CTRL base 0x0180",s["epCtrl"]&0xffff==0x0180),
          ("single buffer upper half zero",s["bank"]>>16==0),
          ("bank0 AVAIL/FULL/length96",s["bank"]&0x87ff==0x8460)) if not ok]
    before_q=quiet(b); blocked_q=quiet(c); blocked_a=armed(c)
    rb=[k for k in ("epCtrl","bank") if b[k]!=c[k]]
    if (b["flags"]^c["flags"])&0x18: rb.append("USBD_BUSY/CLAIM")
    neutral=c["abort"]==c["done"]==0
    dt=c["us"]-b["us"]
    timing=dt<0 or dt>=250
    if tag==0 or armed(b):
        kind="inconclusive: retained before sample contradicts exact reachable preconditions"
    elif before_q:
        kind="first-sample quiet predicate failed"
    elif timing and not blocked_q and not blocked_a and not rb and neutral:
        kind="second-sample timing window failed with matching recorded guard/ownership"
    elif blocked_q or blocked_a or rb or not neutral or timing:
        kind="second-sample recorded predicate failure"
    else:
        kind="inconclusive from retained fields"
    return dict(classification=kind,oldSetup=tag,before=b,blocked=c,deltaUs=dt,
                timerRegressed=dt<0,timerLimitReached=dt>=250,beforeQuietFailures=before_q,
                blockedQuietFailures=blocked_q,blockedArmFailures=blocked_a,
                blockedReadbackChanges=rb,blockedAbortDoneInitiallyClear=neutral,
                armBeforeConsistent=not armed(b),callerOrErrnoAttributed=False)

def decode(raw):
    t=raw.decode("utf8","strict")
    for x in ("Open On-Chip Debugger 0.12.0","TARGET_NAMES=rp2040.sram","TARGET_TYPE=mem_ap","DAP_NAMES=rp2040.dap0",
              "T117_BOUNDED_MATCH sets=1 words=24 bytes=96","shutdown command invoked"):
        need(t.splitlines().count(x)==1,f"missing or repeated exact marker {x}")
    need(t.count("serial=5044466888A8CC1C")==1 and "clock speed 1000 kHz" in t,"wrong observed adapter/speed")
    for l in t.splitlines():
        if re.search(r"^Warn|^Error|Cortex-M|lockup|halted|failed|unable",l,re.I):
            need(l=="Warn : Could not determine executable path, using configured BINDIR.",f"actual attach diagnostic: {l}")
    scope=[]; vals=[]
    for l in t.splitlines():
        if l.startswith("T117_SCOPE "): scope.append(l.split()[1])
        if not l.startswith("T117_WORDS "): continue
        _,a,n,clk,*w=l.split()
        lo=[int(x,0) for x in w]; a=int(a,0); n=int(n)
        need(len(lo)==n and all(0<=x<=0xffffffff for x in lo),"invalid actual read count")
        vals.append((a,n,lo,int(clk.split("=")[1])))
    need(scope==["before-init","after-init"]+[f"s{i}" for i in range(len(MAP))]+["before-shutdown"]
         and [(v[0],v[1]) for v in vals]==list(MAP),"wrong actual scope/literal order")
    own,cookie,tag,b0,b1,c0,c1=(row[2] for row in vals)
    need(own==[0x20001478] and tuple(cookie)==COOKIE,"observed owner/cookie does not tie to T115")
    def fields(head,foot):
        ctl,bank,buf=head
        irq,conf,setup,flags,t0,t1=foot
        return dict(epCtrl=ctl,bank=bank,bufStatus=buf,nvicPending=irq,config=conf,setup=setup,
                    flags=flags,us=t0|(t1<<32))
    b=fields(b0,b1); c=dict(fields(c0[2:],c1),abort=c0[0],done=c0[1])
    return classify(tag[0],b,c)

def main(args):
    s,m,n,q=inputs()
    t=program(s,m,n,q)
    emit,save,sha,us=(s[k] for k in ("emit","save","sha","us"))
    if args==["--audit-only"]:
        emit("file-only",scope="one fixed 96B set, no attach",configSHA256=sha(t.encode())); return
    need(args==["--read-once"],"only released T117 read-once stage")
    D.mkdir(mode=0o700)
    for p,d in m["STOCK"].items(): s["pin"](Path(p),d)
    f=D/"memap.cfg"; f.write_bytes(t.encode())
    for k in ("yd","zero"): (D/(k+"-descriptors.bin")).write_bytes(bytes.fromhex(q[k]["descriptorHex"]))
    def passive(label):
        start=us()
        xs=[dict(zip(("yd","zero"),(m["identity_snapshot"](k) for k in ("3-1","3-2")))) for i in (0,1)]
        save(D/f"inventory-{label}.json",dict(startUs=start,endUs=us(),snapshots=xs,expected=xs==[q,q]))
        need(xs==[q,q],"exact held T115 instance/Zero changed")
    passive("before")
    argv=["/usr/bin/openocd","-f",str(f)]; raw=D/"memap-read.log"
    emit("one-mem-ap-session",argv=argv,bytesMax=96,configSHA256=sha(f.read_bytes()),
         runnerSHA256=sha(Path(__file__).read_bytes()),startUs=us(),cpuStateObserved=False)
    rc=None; timeout=False
    try:
        try:
            with raw.open("xb") as o:
                rc=subprocess.run(argv,cwd=D,stdout=o,stderr=subprocess.STDOUT,timeout=3,check=False).returncode
        except subprocess.TimeoutExpired: timeout=True
    finally:
        emit("mem-ap-return",rc=rc,timeout=timeout,endUs=us(),rawSHA256=sha(raw.read_bytes()) if raw.exists() else None)
        passive("after")
    need(rc==0 and not timeout,"one MEM-AP process incomplete; no retry")
    d=decode(raw.read_bytes())
    save(D/"decoded.json",d)
    emit("t117-retained-discriminator",**d)

if __name__=="__main__":
    try: main(sys.argv[1:])
    except (OSError,ValueError,TypeError,KeyError,subprocess.TimeoutExpired) as e:
        print(json.dumps(dict(kind="stop",error=f"{type(e).__name__}: {e}",retry=False)),flush=True)
        sys.exit(1)
