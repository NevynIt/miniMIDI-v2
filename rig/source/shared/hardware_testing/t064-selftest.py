#!/usr/bin/env python3
"""Offline T064 model. No libusb library load, sysfs, subprocess or device access."""
import copy
import importlib.util
import json
import os
from pathlib import Path
import struct
import unittest

here=Path(__file__).resolve().parent
s=importlib.util.spec_from_file_location("collect",here/"t064-collect.py")
a=importlib.util.module_from_spec(s); s.loader.exec_module(a)
# Deliberately model-only; no mapping from this fixture to a target address.
LAYOUT=dict(encoding="little",windows=dict(cookie=dict(address=0x2003f000,bytes=8),
    observer=dict(address=0x2003f040,bytes=48)),fields={
    "phase":[0,1],"fault":[1,1],"unsafeHistory":[2,1],"matchedContext":[3,1],
    "setupSeq":[4,4],"epoch":[8,4],"pending":[12,4],"tag":[16,4],"configured":[20,1],
    "started":[24,8],"last":[32,8]},
    enum=dict(idle=2,observed=9,faultNone=0),layoutSource="SYNTHETIC_OFFLINE_NOT_T066")
BASE=dict(phase=2,fault=0,unsafeHistory=0,matchedContext=0,setupSeq=43,epoch=7,pending=0,tag=0,
          configured=0,started=0,last=0)


class Fake:
    def __init__(self,test):
        self.test=test
        self.nchild=0; self.ncontrol=0
        self.h=object(); self.opened=False
        self.step=10000
    def ticks(self,d):
        self.step+=d
        return self.step
    def bind(self,h):
        if h is not None:
            assert self.opened and h is self.h
        result={"yd":{"path":"3-1","address":123,"cookieNotInHostBinding":True},
                "zero":{"path":"3-2","address":124},"offlineOnly":True}
        if self.test=="changed-parent" and self.ncontrol:
            result["yd"]["address"]=122
        return result
    def open(self):
        assert not self.opened
        self.opened=True
        return self.h,dict(startUs=self.ticks(20),endUs=self.ticks(20),rc=0,step="model-open")
    def close(self,h):
        assert h is self.h and self.opened
        self.opened=False
        return dict(startUs=self.ticks(20),endUs=self.ticks(20),api="model-close")
    def control(self,h):
        assert self.opened and h is self.h and self.nchild==1 and not self.ncontrol
        self.ncontrol+=1
        rc={"out-failure":-7,"no-device":-4}.get(self.test,0)
        return dict(startUs=self.ticks(20),endUs=self.ticks(200),rc=rc,actualLength=0 if rc==0 else None,
                    error=None if rc==0 else "SYNTHETIC_STATUS_ERROR")
    def child(self,p,script):
        assert self.opened and self.nchild==self.ncontrol
        self.nchild+=1
        assert script.count("init\n")==2 and script.count("rp2040.sram read_memory")==4   # noinit + init
        assert " target/rp2040.cfg" not in script and " mem_ap " in script
        start=self.ticks(50)
        st=dict(BASE)
        cb=0x78a9c5e1b14a3455
        if self.test=="dirty-pre": st["unsafeHistory"]=1
        if self.test=="zero-cookie": cb=0
        if p=="post":
            st.update(phase=9,matchedContext=1,setupSeq=44,tag=44,configured=1,started=700000,last=700650)
            if self.test=="wrong-epoch": st["epoch"]=8
            if self.test=="wrong-tag": st["tag"]=43
            if self.test=="expired": st["last"]=950000
            if self.test=="cookie-changed": cb^=1
            if self.test=="post-dirty": st["fault"]=1
        h=bytearray(48)
        for k,(off,n) in LAYOUT["fields"].items():
            h[off:off+n]=st[k].to_bytes(n,"little")
        raw=["SYNTHETIC ONLY; not native output",
             "TARGET_NAMES=rp2040.sram","TARGET_TYPE=mem_ap","DAP_NAMES=rp2040.dap0"]
        for i in (1,2):
            for k,rawb in (("cookie",cb.to_bytes(8,"little")),("observer",bytes(h))):
                w=LAYOUT["windows"][k]; q=list(struct.unpack("<"+"I"*(len(rawb)//4),rawb))
                if self.test=="torn-pre" and p=="pre" and i==2 and k=="observer": q[-1]=1
                raw.append(f"T064_WORDS {p} {i} {k} 0x{w['address']:08x} {len(q)} wall_us={self.ticks(50)} "+
                           " ".join(f"0x{v:08x}" for v in q))
        rc=0
        if p=="pre" and self.test=="partial-child":
            del raw[-2:]
            rc=1
        else: raw.append(f"T064_CHILD_DONE {p}")
        raw.append("shutdown command invoked")
        return dict(startUs=start,endUs=self.ticks(20),rc=rc,timedOut=False,
                    argv=["SYNTHETIC_CHILD_NOT_EXECUTED",p],combinedHex=("\n".join(raw)+"\n").encode().hex())


def run(name):
    b=Fake(name)
    rows=[]
    def emit(kind,**x): rows.append(dict(kind=kind,origin="synthetic-only",us=b.step,**x))
    p=dict(origin="synthetic-only",collectorVersion="T064-draft-v1",
           candidate="SYNTHETIC_ONLY_NO_T066_BUILD",profile=a.PROFILE,
           layout=copy.deepcopy(LAYOUT),setupHex=a.SETUP.hex(),timeoutMs=a.TIMEOUT_MS,
           maxChildren=2,maxSets=4,maxBytes=256,hostLifecycle=None)
    r=a.execute(p,b,emit)
    return r,b,rows


class Tests(unittest.TestCase):
    def test_one_success_shaped_raw_export(self):
        r,b,x=run("positive")
        self.assertTrue(r["endToEnd"],r)
        self.assertEqual((b.nchild,b.ncontrol,r["spentSramUpperBoundBytes"]),(2,1,224))
        self.assertEqual([q["phase"] for q in x if q["kind"]=="memap-child"],["pre","post"])
        self.assertEqual(len([q for q in x if q["kind"]=="control"]),1)
        if p:=os.environ.get("T064_SAMPLE"):
            Path(p).write_text("".join(json.dumps(q,separators=(",",":"))+"\n" for q in x))
    def test_bad_pre_never_writes(self):
        for name in ("dirty-pre","zero-cookie","torn-pre","partial-child"):
            with self.subTest(name=name):
                r,b,_=run(name)
                self.assertEqual((b.nchild,b.ncontrol),(1,0))
                self.assertFalse(r["endToEnd"])
    def test_invalid_after_retains_host_only(self):
        for name in ("wrong-epoch","wrong-tag","expired","cookie-changed","post-dirty","changed-parent"):
            with self.subTest(name=name):
                r,b,_=run(name)
                self.assertEqual(b.ncontrol,1)
                self.assertEqual(b.nchild,1 if name=="changed-parent" else 2)
                self.assertTrue(r["hostStatusMatched"])
                self.assertFalse(r["observerMatched"] or r["endToEnd"])
    def test_failure_separated_and_no_retry(self):
        r,b,_=run("out-failure")
        self.assertEqual((b.nchild,b.ncontrol),(2,1))
        self.assertFalse(r["hostStatusMatched"] or r["endToEnd"])
        self.assertTrue(r["observerMatched"])
        r,b,_=run("no-device")
        self.assertEqual((b.nchild,b.ncontrol),(1,1))
        self.assertFalse(r["hostStatusMatched"] or r["observerMatched"] or r["endToEnd"])
    def test_bad_maps_never_emit_a_child(self):
        for error in ("MMIO","oversize","overlap","fieldOutside"):
            with self.subTest(error=error):
                l=copy.deepcopy(LAYOUT)
                if error=="MMIO": l["windows"]["observer"]["address"]=0x40000000
                if error=="oversize": l["windows"]["observer"]["bytes"]=60
                if error=="overlap": l["windows"]["observer"]["address"]=0x2003f000
                if error=="fieldOutside": l["fields"]["last"]=[48,4]
                with self.assertRaises(ValueError): a.program("pre",l)
    def test_fixed_out_data_and_budget_enforced(self):
        class Lib:
            def libusb_control_transfer(self,*args):
                self.got=args
                return 0
        l=Lib(); b=a.StockControl(l)
        h=123
        self.assertEqual(b.control(h)["rc"],0)
        self.assertEqual(l.got,(h,0x40,0x5e,0x534f,0x0200,None,0,250))
        with self.assertRaises(ValueError): b.control(h)


if __name__=="__main__":
    unittest.main(verbosity=2)
