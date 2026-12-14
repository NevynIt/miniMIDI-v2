#!/usr/bin/env python3
"""T087: offline host sequencing only. No native dispatch, linked map or read allowance."""
import ctypes as C
import hashlib
import json
import struct
import sys
import time

# ALSA lib v1.2.8 public enums; no fallback plugin/access mode.
CAPTURE,NONBLOCK,RW_INTERLEAVED,S16_LE=1,1,3,2
PREPARED,RUNNING,XRUN=2,3,4
FRAMES,RATE,CH,BYTES=3072,48000,1,6144
FRAME_US_Q=1_000_000
READINESS_CALL_LIMIT=64
WAIT_SLICE_MS=20

def need(ok,message):
    if not ok: raise ValueError(message)
def mono(): return time.monotonic_ns()//1000
def frame_growth(us):
    need(type(us) is int and us>=0,"invalid/expired time budget")
    return (RATE*us+FRAME_US_Q-1)//FRAME_US_Q
def hardware_name(binding):
    ns=tuple(binding[k] for k in ("card","device","subdevice"))
    need(all(type(n) is int and 0<=n<=1024 for n in ns),"not exact mapped hardware substream")
    return f"hw:{ns[0]},{ns[1]},{ns[2]}"

class StockAlsa:
    """Typed bindings reviewed offline. Never instantiated by the CLI/self test."""
    def __init__(self):
        self.lib=C.CDLL("libasound.so.2")
        P,I,U,UL,SL=C.c_void_p,C.c_int,C.c_uint,C.c_ulong,C.c_long
        PP=C.POINTER(P); PI=C.POINTER(I); PU=C.POINTER(U); PUL=C.POINTER(UL)
        # All are in the T086 resolved set; snd_pcm_prepare intentionally unused
        # (exact stock hw_params calls prepare). No recover, drop, detach or ctl.
        defs=(
            ("asoundlib_version",[],C.c_char_p),("strerror",[I],C.c_char_p),
            ("pcm_open",[PP,C.c_char_p,I,I],I),("pcm_close",[P],I),
            ("pcm_info_malloc",[PP],I),("pcm_info_free",[P],None),("pcm_info",[P,P],I),
            ("pcm_info_get_card",[P],I),("pcm_info_get_device",[P],U),
            ("pcm_info_get_subdevice",[P],U),("pcm_info_get_stream",[P],I),
            ("pcm_hw_params_malloc",[PP],I),("pcm_hw_params_free",[P],None),
            ("pcm_hw_params_any",[P,P],I),
            ("pcm_hw_params_set_access",[P,P,I],I),("pcm_hw_params_set_format",[P,P,I],I),
            ("pcm_hw_params_set_channels",[P,P,U],I),("pcm_hw_params_set_rate",[P,P,U,I],I),
            ("pcm_hw_params_set_rate_resample",[P,P,U],I),
            ("pcm_hw_params",[P,P],I),("pcm_hw_params_current",[P,P],I),
            ("pcm_hw_params_get_access",[P,PI],I),("pcm_hw_params_get_format",[P,PI],I),
            ("pcm_hw_params_get_channels",[P,PU],I),("pcm_hw_params_get_rate",[P,PU,PI],I),
            ("pcm_hw_params_get_buffer_size",[P,PUL],I),("pcm_hw_params_get_period_size",[P,PUL,PI],I),
            ("pcm_sw_params_malloc",[PP],I),("pcm_sw_params_free",[P],None),
            ("pcm_sw_params_current",[P,P],I),("pcm_sw_params_set_avail_min",[P,P,UL],I),
            ("pcm_sw_params_set_start_threshold",[P,P,UL],I),("pcm_sw_params",[P,P],I),
            ("pcm_state",[P],I),("pcm_start",[P],I),("pcm_wait",[P,I],I),("pcm_avail_update",[P],SL),
            ("pcm_status_malloc",[PP],I),("pcm_status_free",[P],None),("pcm_status",[P,P],I),
            ("pcm_status_get_state",[P],I),("pcm_status_get_avail",[P],UL),("pcm_readi",[P,P,UL],SL)
        )
        for name,args,ret in defs:
            f=getattr(self.lib,"snd_"+name); f.argtypes=args; f.restype=ret
        need(self.lib.snd_asoundlib_version()==b"1.2.8","not exact T086 libasound runtime")

        self._data=(C.c_ubyte*BYTES)()
        self._ptr=C.cast(self._data,C.c_void_p)

    def calls(self,call):
        """One API trace wrapper supplied by the owning parent; no per-call fallback."""
        self.call=call
    def _invoke(self,name,*args):
        return getattr(self.lib,"snd_"+name)(*args)
    def error(self,rc):
        p=self.lib.snd_strerror(rc)
        return p.decode("utf8","replace") if p else None
    def checked(self,name,*args):
        rc=self.call("snd_"+name,lambda:self._invoke(name,*args))
        need(rc==0,f"snd_{name} rc={rc}: {self.error(rc) if rc<0 else 'unexpected'}")
    def open(self,hw):
        h=C.c_void_p()
        rc=self._invoke("pcm_open",C.byref(h),hw.encode("ascii"),CAPTURE,NONBLOCK)
        return rc,h if h else None
    def _use(self,typename,fn):
        q=C.c_void_p()
        self.checked(typename+"_malloc",C.byref(q))
        try: return fn(q)
        finally: self._invoke(typename+"_free",q)  # local parameter memory only
    def identity(self,h):
        def read(p):
            self.checked("pcm_info",h,p)
            return tuple(self._invoke("pcm_info_get_"+k,p) for k in ("card","device","subdevice","stream"))
        return self._use("pcm_info",read)
    def params(self,h):
        def configure(p):
            q="pcm_hw_params"
            self.checked(q+"_any",h,p)
            self.checked(q+"_set_access",h,p,RW_INTERLEAVED)
            self.checked(q+"_set_format",h,p,S16_LE)
            self.checked(q+"_set_channels",h,p,CH)
            self.checked(q+"_set_rate_resample",h,p,0)
            self.checked(q+"_set_rate",h,p,RATE,0) # exact, not *_near
            self.checked(q,h,p) # stock ALSA performs the ordinary prepare
            self.checked(q+"_current",h,p)
            result={}
            for key,ty,name,has_dir in (
              ("access",C.c_int,"access",False),("format",C.c_int,"format",False),
              ("channels",C.c_uint,"channels",False),("rate",C.c_uint,"rate",True),
              ("buffer",C.c_ulong,"buffer_size",False),("period",C.c_ulong,"period_size",True)):
                v=ty(); dr=C.c_int()
                args=[p,C.byref(v)]+([C.byref(dr)] if has_dir else [])
                self.checked(q+"_get_"+name,*args)
                result[key]=v.value
                if has_dir: result[key+"Direction"]=dr.value
            return result
        return self._use("pcm_hw_params",configure)
    def readiness_config(self,h,buffer):
        def prepare(p):
            q="pcm_sw_params"
            self.checked(q+"_current",h,p)
            self.checked(q+"_set_avail_min",h,p,FRAMES)
            self.checked(q+"_set_start_threshold",h,p,buffer)
            self.checked(q,h,p)
        self._use("pcm_sw_params",prepare)
        # Return codes show applied setters; no claim of getter readback.
    def state(self,h): return self._invoke("pcm_state",h)
    def available(self,h): return self._invoke("pcm_avail_update",h)
    def start(self,h): return self._invoke("pcm_start",h)
    def wait(self,h,ms): return self._invoke("pcm_wait",h,ms)
    def read(self,h,n):
        need(n==FRAMES,"not exact single read length")
        t=mono()
        rc=self._invoke("pcm_readi",h,self._ptr,n)
        e=mono()
        return rc,bytes(self._data[:2*min(n,rc)]) if rc>=0 else b"",t,e
    def close(self,h): return self._invoke("pcm_close",h)

def exact_format(q):
    f=dict(access=RW_INTERLEAVED,format=S16_LE,channels=CH,rate=RATE,rateDirection=0)
    return all(q.get(k)==v for k,v in f.items()) and all(type(q[k]) is int and q[k]>0 for k in ("buffer","period")) \
           and q["period"]<=q["buffer"]

def anchor_common(a):
    need(type(a["cookie"]) is int and 0<a["cookie"]<(1<<64),"missing exact nonzero boot witness")
    need(type(a["reset"]) is int and type(a["mount"]) is int and a["reset"]>=1 and a["mount"]>=1
         and a["config"]==1 and a["fault"]==0 and a["coherent"] is True,
         "dirty or incoherent anchored lifecycle")
def epoch_active(a):
    return (1<=a["epoch"]<=15 and a["producerAlt"]==a["classAlt"]==1
            and a["epIn"]==0x81 and a["asInterface"]==1 and a["firstEpoch"]==a["epoch"]
            and a["firstPacket"]==0 and a["firstLen"]==96 and a["firstTicket"]>0
            and 0<a["startOrd"]<a["firstArmOrd"])
def shared_boot(a,b):
    return all(a[k]==b[k] for k in ("cookie","reset","mount","config"))
def first_terminal(a):
    return (a["firstIrqTicket"]==a["firstConsumedTicket"]==a["firstTicket"]
            and a["firstArmOrd"]<a["firstIrqOrd"]<a["firstConsumedOrd"])
def match_pcm(b,e):
    if len(b)!=BYTES or not 1<=e<=15: return False
    w=struct.unpack(f"<{FRAMES}H",b)
    off=w[0]&0xfff
    band=((e&1)<<15)|((e>>1)<<12)
    return all(v==(band|((off+i)&0xfff)) for i,v in enumerate(w))

def run(plan,pcm,scope,emit,now=mono):
    """Parent owns one ordinary ALSA handle; scope is unbound until an exact ELF/read release.

    scope.identity() is passive only. scope.anchor(phase) must return
    independently checked fields and raw receipts with one actual fixed SRAM
    session for that phase under future reviewed scope. This file supplies no
    SRAM addresses, child count/byte allowance or target/M5 invocation.
    """
    t=plan["budgets"]
    need(set(t)=={"prepareUs","idleUs","preparedUs","readyUs","readUs","postUs","finishUs","guardFrames"}
         and all(type(n) is int and 0<n<=5_000_000 for n in t.values()),
         "missing reviewed finite time/headroom limits")
    need(t["readyUs"]>=64000,"cannot budget readiness for 3,072 at 48 kHz")
    binding=plan["binding"]; hw=hardware_name(binding)
    r=dict(attemptedOpen=False,attemptedStart=False,attemptedReads=0,readRc=None,raw=b"",
           sameBootEpoch=False,passed=False,firstStop=None,closeRc=None,cleanupError=None)
    h=None; q=None; result_epoch=None; compared=False
    def call(name,fn,**args):
        s=now(); v=fn(); e=now()
        need(e>=s,"monotonic clock regressed")
        view=v if type(v) in (str,int,bool,dict) or v is None else None
        emit("api",name=name,handleId=1,startUs=s,endUs=e,result=view,**args)
        return v
    def steady(phase):
        s=now(); seen=scope.identity(); e=now()
        emit("binding",phase=phase,startUs=s,endUs=e,observed=seen,match=seen==binding)
        need(e>=s and seen==binding,f"mapped parent/PCM/Zero/driver drift: {phase}")
    def take(phase,limit):
        s=now(); steady(phase+"-before")
        a=scope.anchor(phase)
        steady(phase+"-after"); e=now()
        emit("anchor",phase=phase,startUs=s,endUs=e,observed=a,budgetUs=limit)
        need(0<=e-s<limit,f"{phase} witness deadline")
        anchor_common(a)
        return a
    emit("plan",plan=plan,hardware=hw,stream=CAPTURE,flags=NONBLOCK,frames=FRAMES,
         sampleBytes=BYTES,ordinaryStart=True,maxPcmReadCalls=1,maxWaitCalls=READINESS_CALL_LIMIT)
    pcm.calls(call)
    try:
        # Target-active phases are not reachable while unbound in this revision.
        idle=take("idle-before-open",t["idleUs"])
        need(idle["withdrawal"] in ("VERIFIED_CLEAN","NOT_EXERCISED") and idle["cleanIdle"] is True
             and idle["producerAlt"]==idle["classAlt"]==0 and idle["refs"]==0 and idle["liveTicket"]==0,
             "no attributable retained clock/withdrawal and clean current idle gate")
        open0=now()
        r["attemptedOpen"]=True
        rc,h=call("snd_pcm_open",lambda:pcm.open(hw),device=hw,stream=CAPTURE,flags=NONBLOCK)
        emit("open-result",handleId=1,rc=rc,handlePresent=h is not None)
        need(rc==0 and h is not None,f"one hw open failed rc={rc}")
        info=call("actual-hw-substream",lambda:pcm.identity(h))
        emit("substream",handleId=1,card=info[0],device=info[1],subdevice=info[2],stream=info[3])
        need(info==tuple(binding[k] for k in ("card","device","subdevice"))+(CAPTURE,),
             "actual hw capture substream does not match planned node")
        steady("after-open-before-hw-params")
        q=call("exact-hw-params-and-readback",lambda:pcm.params(h))
        need(exact_format(q),"not actual exact 48 kHz mono S16_LE interleaved settings")
        cap=q["buffer"]; margin=max(q["period"],t["guardFrames"])
        pre_us=t["readyUs"]+t["readUs"]
        # No sample drained by the first inequality; subtract only a full
        # known read for the post budget. Unknown bulk/period burst reserve
        # must be accepted in the later timing plan, not measured here.
        pre_frames=frame_growth(pre_us)
        post_frames=max(0,pre_frames-FRAMES)+frame_growth(t["postUs"]+t["finishUs"])
        emit("headroom",phase="negotiated",bufferFrames=cap,periodFrames=q["period"],reservedFrames=margin,
             preReadWorstFrames=pre_frames,postReadWorstFrames=post_frames,budgets=t)
        need(FRAMES+margin<cap and pre_frames+margin<cap and post_frames+margin<cap,
             "negotiated ring insufficient for bounded readiness/read/post+finish")
        call("apply-sw-readiness-thresholds",lambda:pcm.readiness_config(h,cap),
             availMin=FRAMES,startThreshold=cap)
        need(call("snd_pcm_state",lambda:pcm.state(h))==PREPARED and 0<=now()-open0<t["prepareUs"],
             "not ordinary PREPARED before start, or negotiation deadline")
        pre=take("prepared-before-start",t["preparedUs"])
        need(shared_boot(idle,pre) and epoch_active(pre) and pre["epoch"]==idle["epoch"]+1,
             "prepared does not independently show one new active epoch in the same boot")
        need(call("snd_pcm_state",lambda:pcm.state(h))==PREPARED,"state changed before ordinary START")
        steady("before-ordinary-START")
        active_start=now()
        ready_deadline=active_start+t["readyUs"]
        read_deadline=ready_deadline+t["readUs"]
        r["attemptedStart"]=True
        need(call("snd_pcm_start",lambda:pcm.start(h))==0,"ordinary START failed")
        avail=-1
        for _ in range(READINESS_CALL_LIMIT):
            need(now()<ready_deadline,"readiness deadline")
            need(call("snd_pcm_state",lambda:pcm.state(h))==RUNNING,"PCM not RUNNING (including XRUN)")
            seen_avail_us=now()
            avail=call("snd_pcm_avail_update",lambda:pcm.available(h))
            need(0<=avail<cap,"availability error/XRUN/ring overrun")
            if avail>=FRAMES: break
            left=ready_deadline-now()
            ms=min(WAIT_SLICE_MS,left//1000)
            need(ms>=1,"readiness deadline")
            need(call("snd_pcm_wait",lambda:pcm.wait(h,ms),timeoutMs=ms) in (0,1),
                 "PCM wait failed/XRUN/unsupported")
        need(FRAMES<=avail and now()<ready_deadline,"not ready in one bounded window")
        # No read call when ring cannot afford the worst accepted path.
        # Timestamps of the exact latest availability are retained by call.
        # Re-evaluate conservatively after any passive/logging overhead.
        steady("immediately-before-read")
        read0=now()
        avail_upper=avail+frame_growth(read0-seen_avail_us)
        worst_before_drain=avail_upper+frame_growth(t["readUs"])
        worst_through_close=max(0,worst_before_drain-FRAMES)+frame_growth(t["postUs"]+t["finishUs"])
        emit("headroom",phase="before-read",availableFrames=avail,bufferFrames=cap,reservedFrames=margin,
             worstBeforeDrain=worst_before_drain,worstThroughClose=worst_through_close)
        read1=now()
        extra=frame_growth(read1-read0)
        need(read1<ready_deadline and worst_before_drain+extra+margin<cap and
             worst_through_close+extra+margin<cap,"insufficient measured immediate ring/time headroom")
        r["attemptedReads"]=1
        rc,raw,api_start,api_end=pcm.read(h,FRAMES) # the sole sample API call
        read_end=now()
        r.update(readRc=rc,raw=raw,readStartUs=api_start,readEndUs=api_end)
        # Preserve actual returned bytes before doing anything with the
        # active observer/close. Use a future private file sink, not a pipe;
        # charge formatting+write to the absolute post-read time/headroom.
        emit("pcm-single-read",handleId=1,api="snd_pcm_readi",requestedFrames=FRAMES,rc=rc,
             startUs=api_start,endUs=api_end,scopeStartUs=read1,scopeEndUs=read_end,
             bytes=len(raw),dataHex=raw.hex(),sha256=hashlib.sha256(raw).hexdigest())
        need(read1<=api_start<=api_end<=read_end and read_end-read1<t["readUs"] and
             read_end<read_deadline,"read deadline/invalid API timestamps")
        need(rc==FRAMES and len(raw)==BYTES,f"single read short/error rc={rc}, captured={len(raw)}")
        post_deadline=api_end+t["postUs"]
        need(call("snd_pcm_state",lambda:pcm.state(h))==RUNNING,"post-read XRUN/not RUNNING")
        left=post_deadline-now()
        need(left>0,"post-read bracket already out of time")
        post=take("active-after-read",left)
        need(shared_boot(pre,post) and epoch_active(post) and
             all(pre[k]==post[k] for k in ("epoch","startOrd","firstArmOrd","firstTicket")) and first_terminal(post) and
             post["hwComplete"]>pre["hwComplete"] and post["swConsumed"]>pre["swConsumed"],
             "post-read cannot corroborate same boot/current epoch and terminal progression")
        need(call("snd_pcm_state",lambda:pcm.state(h))==RUNNING and now()<post_deadline,
             "post-witness deadline/XRUN/not RUNNING")
        r["sameBootEpoch"]=True
        result_epoch=post["epoch"]
    except (OSError,ValueError,TypeError,KeyError) as e:
        r["firstStop"]=f"{type(e).__name__}: {e}"
    finally:
        if h is not None:
            # One ordinary close is the only allowed teardown; it may cause
            # driver SET0. It is not retirement or proof of a quiet bank.
            try:
                begin=now()
                rc=call("snd_pcm_close",lambda:pcm.close(h))
                r["closeRc"]=rc
                end=now()
                need(rc==0 and 0<=end-begin<t["finishUs"],"ordinary close error/deadline")
                if r.get("readEndUs") is not None and r["sameBootEpoch"]:
                    need(end<r["readEndUs"]+t["postUs"]+t["finishUs"],"post-read and close envelope elapsed")
            except (OSError,ValueError,TypeError,KeyError) as e:
                r["cleanupError"]=str(e)
            try: steady("after-close")
            except (OSError,ValueError,TypeError,KeyError) as e:
                if r["cleanupError"] is None: r["cleanupError"]=str(e)
    # Original data and projection are kept independently. Missing bytes
    # are not padded; an error/timeout can never establish P or retirement.
    if r["sameBootEpoch"]: compared=match_pcm(r["raw"],result_epoch)
    r["passed"]=r["sameBootEpoch"] and compared and not r["firstStop"] and not r["cleanupError"]
    r["independentEpoch"]=result_epoch
    emit("receipt",**{k:v for k,v in r.items() if k!="raw"},pcmPatternMatched=compared,
         scope="driver-owned sample only; close is not withdrawal/retirement/ISO/lifecycle evidence")
    return r

if __name__=="__main__":
    sys.exit("T087 offline only: no linked T084 layout, passive guard or native dispatch.")
