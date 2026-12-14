#!/usr/bin/env python3
"""File-only parser for T091 raw MEM-AP receipts (no OpenOCD invocation)."""
import re
import struct
import sys
import json

IDLE="idle-before-open"
PREP="prepared-before-start"
POST="active-after-read"
WORD=re.compile(r"^T091_WORDS ([123]) ([A-Za-z0-9_]+) (0x[0-9a-f]{8}) ([1-9][0-9]*) ([0-9]+) (.*)$")
MARKERS=("TARGET_NAMES=rp2040.sram","TARGET_TYPE=mem_ap","DAP_NAMES=rp2040.dap0","shutdown command invoked",
         "T091_CHILD_DONE","Open On-Chip Debugger 0.12.0","Info : SWD DPIDR 0x0bc12477, DLPIDR 0x00000001")
OK_WARNING="Warn : Could not determine executable path, using configured BINDIR."
PREFIX=0x20001578
OLD_OWNER=0x20001478
OWNER=0x20002440
COOKIE=0x200018f8
def need(x,e):
    if not x: raise ValueError(e)
def f(b,k,i): return int.from_bytes(bytes(b[k+j] for j in range(i)),"little")
def groups(plan,phase,raw,limit):
    rr=plan["readPlan"]
    need(phase in (IDLE,PREP,POST),"unknown approved stage")
    s=raw.decode("utf8","strict")
    lines=s.splitlines()
    need(all(lines.count(t)==1 for t in MARKERS) and s.count("serial=5044466888A8CC1C")==1 and
         "clock speed 1000 kHz" in s,"wrong config/adapter/checkpoint")
    for l in lines:
        if re.search(r"^Warn|^Error|failed|unable|lockup|halted|Cortex-M",l,re.I):
            need(l==OK_WARNING,"unexpected native OpenOCD diagnostic: "+l)
    g=[]
    for l in lines:
        if not l.startswith("T091_WORDS "): continue
        m=WORD.fullmatch(l)
        need(m is not None,"bad original raw word line")
        k,n,a,num,wall,v=m.groups()
        k,a,num,wall=int(k),int(a,0),int(num),int(wall)
        vs=[int(x,0) for x in v.split()]
        need(num==len(vs) and all(0<=j<=0xffffffff for j in vs),"bad original word count")
        g.append((k,n,a,num,wall,vs))
    ws=rr["idlePrefix"] if phase==IDLE else rr["preparedAndRunningPost"]
    ident=rr["footerGuard"]
    def key(w,k):
        return k,w["name"].replace("-","_"),int(w["address"],0),w["count"]
    ext=phase==IDLE and any(x[2]==0x20001624 for x in g)
    if ext: ws=ws+[rr["idleAttemptTail"]]
    schedule=[key(w,k) for k in (1,2) for w in ws]+[key(w,3) for w in ident]
    need([x[:4] for x in g]==schedule and all(a[4]<=b[4] for a,b in zip(g,g[1:])),"unexpected literal order/count/time")
    count=sum(x[3]*4 for x in g)
    allowed=rr["perChildMaxBytes"][("idleAttempt" if ext else "idleNoAttempt") if phase==IDLE
                                    else ("prepared" if phase==PREP else "runningPost")]
    need(count==allowed and count<=limit,"unexpected byte scope")
    # Match the raw passive guard marker before each actual literal (and guards
    # immediately around attachment); never accept only a clean shutdown.
    ops=[l for l in lines if l.startswith(("T064_SCOPE ","T091_WORDS "))]
    need(ops[:2] and len(ops)==2+len(g)*2 and ops[0].startswith("T064_SCOPE before-init ") and
         ops[1].startswith("T064_SCOPE after-init "),"incomplete per-station scope checkpoints")
    for i,(k,n,*_) in enumerate(g):
        need(ops[2+i*2].startswith(f"T064_SCOPE {k}_{n} ") and ops[3+i*2].startswith(f"T091_WORDS {k} {n} "),
             "binding guard missing before actual read")
    sets=[{} for _ in range(3)]
    for k,_,a,n,_,vs in g:
        b=struct.pack(f"<{n}I",*vs)
        for i,v in enumerate(b):
            need(a+i not in sets[k-1],"duplicate byte group")
            sets[k-1][a+i]=v
    need(all(f(b,OWNER,4)==OLD_OWNER for b in sets),"wrong fixed owner value")
    c=[f(b,COOKIE,8) for b in sets]
    need(c[0]!=0 and c==[c[0]]*3,"zero or different cookie across complete bracket")
    if phase==IDLE:
        need(sets[0]==sets[1],"idle/pdw raw pair moved")
        b=sets[0]
        need(f(b,PREFIX,4)==0x31574450 and f(b,PREFIX+4,4)==1,"wrong PDW marker/version")
        phase_,fault,attempt,ver=[f(b,PREFIX+z,4) for z in (144,148,152,168)]
        need(ext==bool(fault or attempt),"tail not selected solely by observed attempt/fault")
        if not ext: need((phase_,fault,attempt,ver)==(0,0,0,0),"not clean NONE prefix")
    return sets,count,ext

def wordset(b):
    def w(k): return f(b,0x20001478+4*k,4)
    d=dict(cookie=f(b,COOKIE,8),reset=w(4),mount=w(5),producerAlt=w(6),epoch=w(7),fault=w(8),stop=w(9),
           ordinal=w(10),stopEpoch=w(11),nArm=w(12),hwComplete=w(13),swConsumed=w(14),nCancel=w(15),
           lastIrq=w(16),lastSw=w(17),refs=w(18),ambiguity=w(19),queueCount=f(b,0x200018e1,1),
           ready=f(b,0x200018e2,1),preparedFlag=f(b,0x200018e3,1),pendingAlt=f(b,0x200018e4,1),
           nextAlt=f(b,0x200018e6,1),classAlt=f(b,0x20001d10,1),config=f(b,0x20001bb5,1),
           epIn=f(b,0x20001b28,1),epSize=f(b,0x20001b2a,2),asInterface=f(b,0x20001b2c,1),
           classMounted=f(b,0x20001b2d,1),liveTicket=f(b,0x20001854,4),liveEpoch=f(b,0x20001858,4),
           liveLen=f(b,0x20001864,2),producerConfig=w(61),preloads=w(60))
    need(d["ready"]==1 and d["classMounted"]==1 and d["fault"]==d["ambiguity"]==d["pendingAlt"]==0 and
         d["producerConfig"]==d["config"]==1 and d["reset"]>0 and d["mount"]>0 and d["ordinal"]>=0,
         "dirty actual current owner/class/config context")
    return d

def decode_active(phase,b0,b1):
    a0,a1=wordset(b0),wordset(b1)
    for b,a in ((b0,a0),(b1,a1)):
        def w(k): return f(b,0x20001478+k*4,4)
        a.update(zip(("startOrd","firstArmOrd","firstTicket","firstEpoch","firstPacket","firstLen","firstBits",
                      "firstIrqTicket","firstConsumedTicket","firstIrqOrd","firstConsumedOrd"),[w(k) for k in range(47,58)]))
        need(a["producerAlt"]==a["classAlt"]==1 and a["epIn"]==0x81 and a["epSize"]==a["firstLen"]==96
             and a["asInterface"]==1 and 1<=a["epoch"]<=15 and a["firstEpoch"]==a["epoch"] and a["firstTicket"]>0
             and a["firstPacket"]==0 and 0<a["startOrd"]<a["firstArmOrd"]<=a["ordinal"] and
             a["firstBits"]==(((a["epoch"]&1)<<15)|((a["epoch"]>>1)<<12)) and
             a["nArm"]>=1 and a["preloads"]>=1,"no real coherent active epoch/packet0")
        need(not a["liveTicket"] or (a["liveEpoch"]==a["epoch"] and a["liveLen"]==96),"crossing live software owner")
        if phase==POST:
            need(a["firstIrqTicket"]==a["firstConsumedTicket"]==a["firstTicket"]
                 and a["firstArmOrd"]<a["firstIrqOrd"]<a["firstConsumedOrd"]<=a["ordinal"],
                 "post sample lacks actual ordered first IRQ/consume")
    invariant=("cookie","reset","mount","config","producerConfig","epoch","producerAlt","classAlt","epIn","epSize",
               "asInterface","startOrd","firstArmOrd","firstTicket","firstEpoch","fault","stop","stopEpoch","nCancel")
    need(all(a0[k]==a1[k] for k in invariant) and all(a0[k]<=a1[k] for k in ("ordinal","nArm","preloads","hwComplete","swConsumed")),
         "active marker drift/regressing counters")
    return dict(a1,coherent=True)

def clock_prefix(b):
    need(f(b,PREFIX+8,4)==0x20002927 and f(b,PREFIX+12,4)==2 and f(b,PREFIX+24,8)>0,
         "no exact linked B2/timer sample")
    sys,usb=(f(b,PREFIX+k,4) for k in (16,20))
    need(47900<=usb<=48100 and sys>=60000 and sys*10>=11*usb,"unqualified retained frequency ratio")
    for at,k,src in ((120,sys,9),(132,usb,11)):
        so,status,result=(f(b,PREFIX+at+x,4) for x in (0,4,8))
        need(so==src and status&0x11==0x11 and status&0x11111100==0 and ((result&0x3fffffe0)>>5)==k,
             "retained FC0 terminal source/status/result mismatch")
    # These are retained firmware telemetry, not a second FC0 or a live clock read.
    sig=[f(b,PREFIX+40+i*4,4) for i in range(20)]
    need(sig[0]&3==2 and sig[1:3]==[0x100,4] and sig[3]&0xe1==1 and sig[4:6]==[0x100,2]
         and sig[6]&0xce0==0x800 and sig[7:9]==[0x100,1]
         and all(sig[i]&0x80000000 for i in (9,13,18)) and sig[19]==0x20002927,
         "retained clock mux/divider/lock signature mismatch")
    return dict(sysKHz=sys,usbKHz=usb,clockSignature=sig)

def released(b,a,p):
    need(tuple(p(k) for k in range(144,172,4) if k!=160)==(4,0,1,5,1,1)
         and 1<=p(160)<=128 and [p(k) for k in range(172,192,4)]==[1,2,3,4,5],
         "PDW1 not one ordered fault-free RELEASED")
    need([p(k) for k in range(192,220,4)]==[1,0,0,0,0,1,1],
         "PDW1 missing actual Audio closure or status submission")
    ticket,epoch,packet,setup,reset,mount=(p(k) for k in range(220,244,4))
    need(min(ticket,setup,reset,mount)>0 and 1<=epoch<=15 and packet==0,"PDW1 invalid old owner")
    samples=[]
    for base in (248,304,360,416,472):
        samples.append([p(base+k) for k in range(0,48,4)]+[p(base+48,8)])
    before,held,cleared,done,blocked=samples
    need(not any(blocked),"PDW1 named blocked fields are not neutral")
    for x in samples[:4]:
        need(x[4]==x[8]==0 and x[9]==1 and x[10]==setup and
             not ((x[5]|x[6])&0x11010 or x[7]&0xa0000),"PDW1 raw quiet/config/setup contradiction")
    clock,request=p(24,8),p(32,8)
    need(0<clock<=before[12]<=request<=held[12]<=cleared[12]<=done[12]
         and request-before[12]<250 and done[12]-request<250,"PDW1 invalid retained timing")
    ctrl,bank,flags=before[2],before[3],before[11]
    need(before[:2]==[0,0] and flags in (0xcd,0xdd) and ctrl&0xcc000000==0x84000000
         and ctrl&0xffff==0x0180 and bank>>16==0 and bank&0x87ff==0x8460,
         "PDW1 before not initially clear with old p0 AVAIL|FULL")
    need(held[:4]==[4,4,ctrl,bank] and held[11]==flags,"PDW1 held old bank/ABORT mismatch")
    dis=ctrl&~(1<<31)
    need(cleared[:4]==[4,4,dis,0] and cleared[11]==(0xc6|(flags&0x18)),
         "PDW1 cleared sample is not held with old USBD owner still recorded")
    need(done[:4]==[0,0,dis,0] and done[11]==0xc6,"PDW1 release not neutral")
    old_data=struct.pack("<48H",*(((epoch&1)<<15)|((epoch>>1)<<12)|i for i in range(48)))
    for base in (528,624):
        need(bytes(p(base+i,1) for i in range(96))==old_data,"PDW1 old p0 payload mismatch")
    def w(i): return f(b,0x20001478+4*i,4)
    need(a["stop"]==3 and a["epoch"]==a["stopEpoch"]==epoch and (a["reset"],a["mount"])==(reset,mount)
         and a["nArm"]==a["preloads"]==a["nCancel"]==1 and a["hwComplete"]==a["swConsumed"]==0
         and (w(58),w(59))==(1,0) and 0<w(36)<w(37)<=a["ordinal"]
         and w(41)==ticket and w(42)==w(43)==w(44)==0,
         "PDW1 contradicted by independent current P1 stop/fence/terminal")
    return dict(withdrawal="VERIFIED_CLEAN",oldTicket=ticket,oldEpoch=epoch,oldSetup=setup,
                wdDurationUs=done[12]-request,ep0StatusSubmitted=True)

def decode_idle(b,ext):
    a=wordset(b)
    ck=clock_prefix(b)
    def p(i,n=4): return f(b,PREFIX+i,n)
    need(a["producerAlt"]==a["classAlt"]==a["epIn"]==a["asInterface"]==a["preparedFlag"]==0
         and a["queueCount"]==a["liveTicket"]==0 and all(f(b,addr,4)==0 for addr in
          (0x20001868,0x2000187c,0x20001510,0x20001514,0x20001518,0x2000152c)),
         "not clean current idle/no pending owners")
    # T087 expects live unresolved refs, not the retained P1 snapshot slot.
    # Preserve that original separately; only the checked actual tickets and queue
    # determine the T087 input. No current MMIO inspection is implied.
    a["retainedRefs"]=a["refs"]
    a["refs"]=0
    if not ext:
        need(p(32,8)==0 and not any(p(i) for i in range(144,172,4)) and
             a["epoch"]==a["stop"]==a["stopEpoch"]==a["nArm"]==a["preloads"]==
             a["hwComplete"]==a["swConsumed"]==a["nCancel"]==0,
             "WD_NONE is not independently pristine")
        wd=dict(withdrawal="NOT_EXERCISED",oldTicket=0)
    else:
        wd=released(b,a,p)
    return dict(a,**ck,**wd,coherent=True,cleanIdle=True)

def decode(plan,phase,raw,limit):
    sets,n,ext=groups(plan,phase,raw,limit)
    d=decode_idle(sets[0],ext) if phase==IDLE else decode_active(phase,*sets[:2])
    return dict(d,readBytes=n)
if __name__=="__main__":
    sys.exit("T091 decoder is an offline component, no native dispatch.")
