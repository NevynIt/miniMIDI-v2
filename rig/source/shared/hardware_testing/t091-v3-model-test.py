#!/usr/bin/env python3
"""Synthetic/file and dummy subprocess only; no live launcher/device/backend."""
import ctypes as C
import json
import os
from pathlib import Path
import runpy
import struct
import sys
import tempfile
import unittest

here=Path(__file__).parent
H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
previous=runpy.run_path(str(here/"t091-model-test.py"))
G=runpy.run_path(str(here/"t091-guard-v3.py"))
D=runpy.run_path(str(here/"t091-decode-v2.py"))
L=runpy.run_path(str(here/"t091-p1d2-v3.py"))
P=previous["N"]
IDLE=D["IDLE"]
prep=D["PREP"]
base=0x20001578

def console(phase=IDLE,mode="none",mutate=None):
    raw=previous["raw_console"](phase,tail=mode=="release")
    bytes_= {}
    def set_(a,w,v):
        for i,k in enumerate(v.to_bytes(w,"little")): bytes_[a+i]=k
    def pdw(i,v,n=4): set_(base+i,n,v)
    def w(i,v): set_(0x20001478+4*i,4,v)
    for i,v in {0:2,1:0x100,3:1,4:0x100,6:0x800,7:0x100,9:1<<31,13:1<<31,18:1<<31}.items():
        pdw(40+i*4,v)
    if mode=="release":
        for i,v in {7:2,9:3,10:22,11:2,12:1,15:1,18:7,36:20,37:22,41:38,58:1,60:1}.items():
            w(i,v)
        pdw(32,4800,8)
        for i,v in {156:5,160:6,164:1,172:1,176:2,180:3,184:4,188:5,192:1,212:1,216:1,
                    220:38,224:2,232:6,236:2,240:1}.items(): pdw(i,v)
        def sample(i,rd,ctrl,bank,flags,us):
            for j,v in enumerate([rd,rd,ctrl,bank,0,0x200,0x200,0x40000,0,1,6,flags]):
                pdw(i+4*j,v)
            pdw(i+48,us,8)
        sample(248,0,0x84000180,0x8460,0xdd,4791)
        sample(304,4,0x84000180,0x8460,0xdd,4808)
        sample(360,4,0x04000180,0,0xde,4839)
        sample(416,0,0x04000180,0,0xc6,4843)
        for i in range(48):
            for j in (528,624): pdw(j+i*2,0x1000+i,2)
    if mutate:
        where,n,v=mutate
        set_(where,n,v)
    lines=[]
    for l in raw.decode().splitlines():
        if not l.startswith("T091_WORDS"):
            lines.append(l)
            continue
        _,k,n,a,num,stamp,*words=l.split()
        loc=int(a,0)
        data=bytearray(struct.pack(f"<{num}I",*[int(x,0) for x in words]))
        for i in range(len(data)):
            if loc+i in bytes_: data[i]=bytes_[loc+i]
        lines.append(" ".join(("T091_WORDS",k,n,a,num,stamp,*[hex(x) for x in struct.unpack(f"<{num}I",data)])))
    return ("\n".join(lines)+"\n").encode()

class Case(unittest.TestCase):
    def test_exact_none_release_and_unchanged_active_scopes(self):
        for mode,bytes_,expected in (("none",788,"NOT_EXERCISED"),("release",1884,"VERIFIED_CLEAN")):
            d=D["decode"](P,IDLE,console(mode=mode),1884)
            self.assertEqual((d["withdrawal"],d["readBytes"]),(expected,bytes_))
            self.assertEqual(d["refs"],0)
            if mode=="release":
                self.assertEqual((d["retainedRefs"],d["oldTicket"],d["wdDurationUs"]),(7,38,43))
        for phase in (prep,D["POST"]):
            self.assertEqual(D["decode"](P,phase,console(phase),372)["readBytes"],372)
        with self.assertRaisesRegex(ValueError,"byte scope"):
            D["decode"](P,IDLE,console(mode="release"),788)

    def test_exact_mutations_fail(self):
        for a,w,x,msg in [
            (base+44,4,0x200,"clock mux"),
            (base+248+20,4,0x1000,"raw quiet"),
            (base+416+28,4,0x20000,"raw quiet"),
            (base+360+44,4,0xc6,"cleared sample"),
            (base+416+44,4,0xde,"not neutral"),
            (base+624,1,0x5d,"payload"),
            (base+416+48,8,5050,"timing"),
            (base+216,4,0,"actual Audio closure or status"),
            (0x2000151c,4,39,"current P1"),
            (0x20001868,4,1,"pending owners"),
            (0x20001b28,1,0x81,"pending owners"),
        ]:
            with self.subTest(a=hex(a)), self.assertRaisesRegex(ValueError,msg):
                D["decode"](P,IDLE,console(mode="release",mutate=(a,w,x)),1884)
        with self.assertRaisesRegex(ValueError,"not independently pristine"):
            D["decode"](P,IDLE,console(mutate=(base+32,8,3)),788)

    def test_prepared_gate_enforces_one_new_ticket(self):
        idle=dict(cookie=5,epoch=2,oldTicket=38)
        class Child:
            def __init__(self): self.values=iter((idle,dict(cookie=5,epoch=3,firstTicket=40)))
            def anchor(self,p): return next(self.values)
        s=L["Scope"](lambda:3,3,Child())
        s.anchor(IDLE)
        with self.assertRaisesRegex(ValueError,"one new same-boot"):
            s.anchor(prep)

    def test_c_home_exact_resolver_model_and_no_config_graph(self):
        # C memory API for exact pointer semantics; modeled config path
        # and libasound calls are not native /usr or a real libasound load.
        class Lib:
            pass
        libc=C.CDLL(None)
        malloc=libc.malloc; malloc.argtypes=[C.c_size_t]; malloc.restype=C.c_void_p
        root=bytes(10117)
        with tempfile.TemporaryDirectory() as td:
            p=Path(td)/"alsa.conf"; p.write_bytes(root)
            G["CHomeConfig"].inspect.__globals__["STOCK_CONFIG_TOP"]=td
            G["CHomeConfig"].inspect.__globals__["ALSA_STOCK"]=G["sha"](root)
            fake=Lib()
            seen=[]
            def resolver(lit,out):
                seen.append(lit)
                data=td.encode()+lit[1:]+b"\x00"
                addr=malloc(len(data)); C.memmove(addr,data,len(data))
                C.cast(out,C.POINTER(C.c_void_p))[0]=addr
                return 0
            fake.snd_user_file=resolver
            z=G["CHomeConfig"](fake,{"HOME":td})
            z.getenv=lambda b:td.encode() if b==b"HOME" else None
            # Explicitly model the absent site/user override paths.
            real=z.pathstat
            z.pathstat=lambda p,missing:None if missing else real(p,False)
            d=z.inspect()
            self.assertEqual(seen,[b"~/.asoundrc",b"~/.config/alsa/asoundrc"])
            self.assertEqual(d["home"],td)
            self.assertEqual(len(d["absentOrEmpty"]),8)
            fake.snd_user_file=lambda *_:-1
            q=G["CHomeConfig"](fake,{"HOME":td})
            q.getenv=z.getenv
            with self.assertRaisesRegex(ValueError,"unexpected snd_user_file"): q.inspect()

    def test_reject_unpinned_boot_and_worker_without_spent_marker(self):
        with tempfile.TemporaryDirectory() as wd:
            wd=Path(wd)
            (wd/"admission.json").write_text("{}")
            with self.assertRaisesRegex(ValueError,"file digest mismatch"):
                L["approved"](wd,"1"*64,P)
            with self.assertRaisesRegex(ValueError,"not supervised worker"):
                L["main"](["--worker",str(wd),"1"*64])

    def test_supervisor_v2_watchdog_and_t087_unchanged_one_attempt(self):
        for mode,stop in (("normal",None),("outer","outer-cutoff"),("active","active-cutoff"),
                          ("double","duplicate-active-arm")):
            with self.subTest(mode=mode),tempfile.TemporaryDirectory() as td:
                marks=[]
                r=G["supervise"]([sys.executable,"-I","-B",str(here/"t091-model-test.py"),"child",mode],
                                 td,lambda k,**x:marks.append((k,x)),total=600000,active=110000)
                self.assertEqual((r["cutoff"],r["cleanupUnproven"]),(stop,stop is not None))
                raw=(Path(td)/"worker.jsonl").read_text()
                self.assertIn("original fake data",raw)
                self.assertEqual("ACK returned" in raw,mode!="outer")
                self.assertEqual(sum(k=="worker-launched" for k,_ in marks),1)
        fake=previous["fake"]
        class FF(fake["Fake"]):
            def params(self,h):
                a=super().params(h)
                if self.mode!="small-ring": a["buffer"]=32768
                return a
        for c in ("success","small-ring","busy","short","eagain","wrong-post-cookie"):
            f=FF(c)
            r=G["invoke_t087"](P,previous["P"],fake["PLAN"]["binding"],f,f,lambda *_,**__:None,
                               reserve=1536,now=f.clock.now)
            self.assertEqual(r["passed"],c=="success")
            self.assertEqual(f.api.count("open"),1)
            self.assertLessEqual(f.api.count("start"),1)
            self.assertLessEqual(f.api.count("read"),1)
            if c in ("small-ring","busy"): self.assertEqual(f.api.count("start"),0)

    def test_numeric_card_fallback_veto_before_any_mock_backend_open(self):
        class Sym:
            def __init__(self, value): self.value=value
            def __call__(self,*_): return self.value
        class Lib:
            snd_config_topdir=Sym(b"/usr/share/alsa")
            snd_pcm_type=Sym(0)
        opened=[]
        class Base:
            def __init__(self): self.lib=Lib()
            def open(self,hw): opened.append(hw); return 0,"mock-handle"
        class Config:
            def inspect(self): return "pinned"
        with tempfile.TemporaryDirectory() as td:
            dev=Path(td)/"dev"
            dev.mkdir()
            legacy=dev/"aload2"
            zero=dev/"aload0"
            zero.write_text("unrelated card: must not be accessed")
            check=L["no_legacy_aload"]
            self.assertEqual(check(2,dev)["result"],"ENOENT")
            mock=G["stock_alsa"]({"StockAlsa":Base},Config(),"pinned",lambda:0,lambda *_:None,
                                 lambda hw:check(2,dev))
            legacy.symlink_to(dev/"missing-target")
            with self.assertRaisesRegex(ValueError,"legacy fallback not excluded"): mock.open("hw:2,0,0")
            self.assertEqual(opened,[])
            legacy.unlink()
            legacy.write_text("presence alone blocks")
            with self.assertRaisesRegex(ValueError,"legacy fallback not excluded"): mock.open("hw:2,0,0")
            self.assertEqual(opened,[])
            legacy.unlink()
            alias=dev.parent/"dev-alias"
            alias.symlink_to(dev)
            with self.assertRaisesRegex(ValueError,"ambiguous /dev ancestry"): check(2,alias)
            mock_no_guard=G["stock_alsa"]({"StockAlsa":Base},Config(),"pinned",lambda:0,lambda *_:None)
            with self.assertRaisesRegex(ValueError,"missing passive"): mock_no_guard.open("hw:2,0,0")
            self.assertEqual(opened,[])
            self.assertEqual(mock.open("hw:2,0,0"),(0,"mock-handle"))
            self.assertEqual(opened,["hw:2,0,0"])

    def test_driver_guard_exact_both_if_before_each_checkpoint(self):
        old=previous["S"]["TARGET_TCL"]
        bindings={k:dict(path=f"/sys/devices/usb3/3-1/3-1:1.{k}",
                        inode=(158,100+i),driverLink=(158,200+i),driverTarget=(158,400))
                  for i,k in enumerate(("0","1"))}
        parent=previous["BA"]["scope_tcl"]
        prior=json.loads((H/"T076-boot-native/boot-observed.json").read_text())["binding"]
        scopes=L["guard_driver"](parent(prior),bindings)
        self.assertIn("file lstat /sys/bus/usb/devices/3-1/3-1:1.0/driver al",scopes)
        self.assertIn("file lstat /sys/bus/usb/devices/3-1/3-1:1.1/driver al",scopes)
        self.assertLess(scopes.index("T091 AC/AS driver drift"),scopes.index("T064_SCOPE"))
        body=G["body_for"](P,IDLE,old,scopes)
        self.assertEqual(body.count("rp2040.sram read_memory "),26)
        self.assertNotIn("target/rp2040.cfg",body)

if __name__=="__main__":
    unittest.main(verbosity=2)
