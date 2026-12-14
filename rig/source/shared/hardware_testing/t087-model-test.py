#!/usr/bin/env python3
"""Offline fake backend only. No library load, proc access, device open or child."""
import copy,json,runpy,struct,sys,unittest
from pathlib import Path
M=runpy.run_path(str(Path(__file__).with_name("t087-alsa-runner.py")))
PLAN=dict(origin="synthetic-only",binding=dict(card=8,device=2,subdevice=0,usbInstance="MODEL-YD-ONLY",probe="MODEL-ZERO"),
          budgets=dict(prepareUs=150000,idleUs=200000,preparedUs=200000,readyUs=100000,
                       readUs=16000,postUs=165000,finishUs=20000,guardFrames=1536))
class Clock:
    def __init__(self): self.t=1
    def now(self): return self.t
    def add(self,u): self.t+=u
class Fake:
    def __init__(self,mode):
        self.mode=mode; self.clock=Clock(); self.api=[]; self.token=object(); self.opened=False
        self.last=0; self.ran=False; self.an=[]; self.finished=False
    def calls(self,call): pass
    def mark(self,k,h=None,t=50):
        assert h is None or h is self.token and self.opened
        self.clock.add(t); self.api.append(k)
    def identity(self,h=None):
        if h is None:
            v=dict(PLAN["binding"])
            self.clock.add(70)
            if self.mode=="drift-after-read" and self.api.count("read"):
                v["usbInstance"]="REPLACED"
            return v
        self.mark("info",h)
        return (8,2,1 if self.mode=="wrong-subdevice" else 0,1)
    def anchor(self,phase):
        self.clock.add(130000 if self.mode!="post-time" or phase!="active-after-read" else 200000)
        self.an.append(phase)
        a=dict(source="SYNTHETIC_OLD_NO_ADDRS",cookie=0x9ea17d90,reset=2,mount=1,config=1,fault=0,coherent=True)
        if phase=="idle-before-open":
            assert not self.api
            a.update(epoch=1,withdrawal="VERIFIED_CLEAN",cleanIdle=True,producerAlt=0,classAlt=0,refs=0,liveTicket=0)
            if self.mode=="dirty-idle": a["cleanIdle"]=False
        else:
            assert self.opened
            a.update(epoch=2,producerAlt=1,classAlt=1,epIn=0x81,asInterface=1,firstEpoch=2,
                     firstPacket=0,firstLen=96,firstTicket=101,startOrd=14,firstArmOrd=15,
                     swConsumed=0,hwComplete=0)
            if phase=="prepared-before-start":
                assert not self.ran
                if self.mode=="wrong-pre-cookie": a["cookie"]+=1
                if self.mode=="not-active-prepared": a["classAlt"]=0
            else:
                assert self.api.count("read")==1 and self.ran
                a.update(firstIrqTicket=101,firstConsumedTicket=101,
                         firstIrqOrd=16,firstConsumedOrd=17,swConsumed=65,hwComplete=65)
                if self.mode=="wrong-post-epoch": a.update(epoch=3,firstEpoch=3)
                if self.mode=="wrong-post-cookie": a["cookie"]+=1
                if self.mode=="missing-terminal": a["firstConsumedTicket"]=0
        return a
    def open(self,hw):
        assert hw=="hw:8,2,0" and not self.opened and "open" not in self.api
        self.mark("open")
        if self.mode=="busy": return -16,None
        self.opened=True
        return 0,self.token
    def params(self,h):
        self.mark("params",h)
        return dict(rate=47999 if self.mode=="wrong-rate" else 48000,rateDirection=0,
                    format=2,access=3,channels=1,period=1024,buffer=6144 if self.mode=="small-ring" else 16384)
    def readiness_config(self,h,b): self.mark("sw",h)
    def state(self,h):
        self.mark("state",h)
        if self.mode=="xrun-after-read" and self.api.count("read"): return 4
        return 3 if self.ran else 2
    def start(self,h):
        assert not self.ran and self.an[-1]=="prepared-before-start"
        self.mark("start",h)
        if self.mode=="start-error": return -32
        self.ran=True
        return 0
    def available(self,h):
        self.mark("avail",h)
        if self.mode=="availability-error": return -32
        if self.mode=="dynamic-ring": return 15700 # refuses after seeing dynamic near-full ring
        return self.last
    def wait(self,h,ms):
        assert 1<=ms<=20
        self.mark("wait",h,ms*1000)
        if self.mode=="wait-error": return -32
        if self.mode=="no-ready": return 0
        self.last+=960
        return 1
    def read(self,h,n):
        assert n==3072 and self.ran and "read" not in self.api
        start=self.clock.now()
        self.mark("read",h,17000 if self.mode=="read-time" else 100)
        end=self.clock.now()
        rc={"eagain":-11,"short":3000}.get(self.mode,3072)
        b=b"".join(struct.pack("<H",0x1000|((0xff0+i)&0xfff)) for i in range(max(rc,0)))
        if self.mode=="bad-pcm": b=b[:50]+bytes([b[50]^8])+b[51:]
        return rc,b,start,end
    def close(self,h):
        self.mark("close",h)
        assert not self.finished
        self.opened=False; self.finished=True
        return -5 if self.mode=="close-error" else 0

def exercise(mode):
    p=copy.deepcopy(PLAN); f=Fake(mode); z=[]
    def emit(k,**r): z.append(dict(kind=k,origin="synthetic-only",**r))
    r=M["run"](p,f,f,emit,now=f.clock.now)
    return r,f,z

class Tests(unittest.TestCase):
    def test_exact_capture(self):
        r,f,z=exercise("success")
        self.assertTrue(r["passed"],r)
        self.assertEqual((r["attemptedReads"],r["readRc"],len(r["raw"]),r["independentEpoch"]),(1,3072,6144,2))
        self.assertEqual(f.an,["idle-before-open","prepared-before-start","active-after-read"])
        self.assertEqual((f.api.count("open"),f.api.count("start"),f.api.count("read"),f.api.count("close")),(1,1,1,1))
        self.assertTrue(all(x["origin"]=="synthetic-only" for x in z))
    def test_pre_open_and_pre_start_stops(self):
        for case,nopen,close in (("dirty-idle",0,0),("busy",1,0),("wrong-subdevice",1,1),("wrong-rate",1,1),
                          ("small-ring",1,1),("wrong-pre-cookie",1,1),("not-active-prepared",1,1)):
            with self.subTest(case=case):
                r,f,z=exercise(case)
                self.assertFalse(r["passed"])
                self.assertEqual((f.api.count("open"),f.api.count("start"),f.api.count("read"),f.api.count("close")),
                                 (nopen,0,0,close))
    def test_no_read_on_start_readiness_or_headroom_failure(self):
        for case in ("start-error","availability-error","wait-error","no-ready","dynamic-ring"):
            with self.subTest(case=case):
                r,f,z=exercise(case)
                self.assertFalse(r["passed"])
                self.assertEqual((f.api.count("open"),f.api.count("start"),f.api.count("read"),f.api.count("close")),(1,1,0,1))
    def test_no_replay_after_attempt(self):
        for case in ("eagain","short","read-time","xrun-after-read","drift-after-read",
                     "wrong-post-epoch","wrong-post-cookie","missing-terminal","post-time","bad-pcm","close-error"):
            with self.subTest(case=case):
                r,f,z=exercise(case)
                self.assertFalse(r["passed"])
                self.assertEqual((f.api.count("open"),f.api.count("start"),f.api.count("read"),f.api.count("close")),(1,1,1,1))
                rows=[x for x in z if x["kind"]=="pcm-single-read"]
                self.assertEqual(len(rows),1)
                self.assertEqual(rows[0]["bytes"],len(r["raw"]))
                if case=="short": self.assertEqual(len(r["raw"]),6000)
                if case=="eagain": self.assertEqual(len(r["raw"]),0)
    def test_math(self):
        self.assertEqual(M["frame_growth"](64000),3072)
        self.assertEqual(M["frame_growth"](1),1)
        self.assertEqual(M["frame_growth"](130000),6240)
        self.assertFalse(M["match_pcm"](bytes(6144),0))
if __name__=="__main__":
    unittest.main(verbosity=2)
