#!/usr/bin/env python3
"""Only synthetic mappings/raw words/PCM and subprocess-only watchdog children."""
import copy, os, runpy, struct, sys, tempfile, time, unittest
from pathlib import Path
H=Path(os.environ["TINYRIG_SHARED"])/"hardware_testing"
D=Path(__file__).resolve().parent
M=runpy.run_path(str(D/"t091-guard.py"))
Q=runpy.run_path(str(D/"t091-decode.py"))
N,P,S,BA=M["elf_inputs"](H)
# Avoid a second model dataset: execute T087 fake functions in this test
# namespace with the existing pinned dependencies, no library load.
fake_src=(H/"t087-model-test.py").read_text()
fake=dict(__name__="t091_previous_model",__file__=str(H/"t087-model-test.py"))
exec(compile(fake_src,str(H/"t087-model-test.py"),"exec"),fake)

def fake_worker(mode,fd,ack):
    fd,ack=int(fd),int(ack)
    print("original fake data persisted before any cutoff",flush=True)
    if mode=="outer": time.sleep(2); return 0
    M["arm_child"](fd,ack)
    print("ARM ACK returned before hypothetical START",flush=True)
    if mode=="active": time.sleep(2); return 0
    if mode=="double":
        os.write(fd,b"ARM\n"); time.sleep(2); return 0
    return 0

def raw_console(phase,*,tail=False,wrong=None):
    rr=N["readPlan"]
    ident=rr["footerGuard"]
    ws=rr["idlePrefix"] if phase==Q["IDLE"] else rr["preparedAndRunningPost"]
    if tail: ws=ws+[rr["idleAttemptTail"]]
    def mem():
        mem={}
        def put(a,n,v): mem.update({a+i:b for i,b in enumerate(v.to_bytes(n,"little"))})
        def word(k,v): put(0x20001478+k*4,4,v)
        for k,v in {4:2,5:1,61:1,10:0}.items(): word(k,v)
        put(0x200018e2,1,1); put(0x20001b2d,1,1); put(0x20001bb5,1,1)
        put(Q["OWNER"],4,Q["OLD_OWNER"]); put(Q["COOKIE"],8,0x123456789ABCDEF)
        p=Q["PREFIX"]
        for k,v in {0:0x31574450,4:1,8:0x20002927,12:2,16:125000,20:48000,24:4500,
                    40+2*4:4,40+5*4:2,40+8*4:1,40+19*4:0x20002927,
                    120:9,124:0x11,128:125000<<5,132:11,136:0x11,140:48000<<5}.items(): put(p+k,4,v)
        if tail: put(p+144,4,4); put(p+152,4,1); put(p+168,4,1)
        if phase in (Q["PREP"],Q["POST"]):
            for k,v in {6:1,7:1,10:12,12:1,60:1,47:10,48:11,49:19,50:1,52:96,53:0x8000}.items(): word(k,v)
            put(0x20001d10,1,1); put(0x20001b28,1,0x81); put(0x20001b2a,2,96); put(0x20001b2c,1,1)
            put(0x20001854,4,19); put(0x20001858,4,1); put(0x20001864,2,96)
            if phase==Q["POST"]:
                for k,v in {10:100,12:65,13:64,14:64,60:65,54:19,55:19,56:12,57:13}.items(): word(k,v)
        return mem
    lines=[x for x in Q["MARKERS"] if x not in ("T091_CHILD_DONE","shutdown command invoked")]
    lines+=["Info : using, serial=5044466888A8CC1C","Info : clock speed 1000 kHz",
            "T064_SCOPE before-init wall_us=1","T064_SCOPE after-init wall_us=2"]
    at=100
    xs=[(i,x) for i in (1,2) for x in ws]+[(3,x) for x in ident]
    missing=False
    for i,x in xs:
        t=mem()
        name=x["name"].replace("-","_")
        a=int(x["address"],0); n=x["count"]
        if wrong=="bad-cookie" and i==3:t[Q["COOKIE"]]^=1
        if wrong=="actual-alt-drift" and i==2:t[0x20001d10]=0
        if wrong=="prefix-drift" and i==2:t[Q["PREFIX"]+168]=1
        if wrong=="loop-extra-tail" and i==3 and not missing:
            missing=True; lines.append("T091_WORDS 3 owner 0x20002440 1 101 0x20001478")
        b=bytes(t.get(a+j,0) for j in range(4*n))
        words=struct.unpack(f"<{n}I",b)
        if not (wrong=="missing-projection" and at==105):
            lines.append(f"T064_SCOPE {i}_{name} wall_us={at}")
        lines.append(f"T091_WORDS {i} {name} {x['address']} {n} {at} "+" ".join(f"0x{v:x}" for v in words))
        at+=1
    lines+=["T091_CHILD_DONE","shutdown command invoked"]
    return ("\n".join(lines)+"\n").encode()

class Case(unittest.TestCase):
    def assertStop(self,fn,reason):
        with self.assertRaisesRegex(ValueError,reason): fn()
    def test_exact_config_root_and_closed_overrides(self):
        src=Path("/usr/share/alsa/alsa.conf").read_bytes()
        with tempfile.TemporaryDirectory() as td:
            d=Path(td)
            p=d/"usr/share/alsa/alsa.conf"; p.parent.mkdir(parents=True); p.write_bytes(src)
            c=M["Config"]({"HOME":"/fixture"},root=d,path_home="/fixture",pw_home="/fixture")
            o=c.inspect()
            self.assertEqual(o["sha256"],M["ALSA_STOCK"])
            p.write_bytes(src+b"\n")
            self.assertStop(c.inspect,"wrong fixed")
            p.write_bytes(src)
            x=d/"fixture/.asoundrc"; x.parent.mkdir(); x.write_text("pcm.hw { type plug }")
            self.assertStop(c.inspect,"site/user")
            x.unlink()
            c.env["ALSA_CONFIG_PATH"]="/fixture/conf"
            self.assertStop(c.inspect,"env override")
            del c.env["ALSA_CONFIG_PATH"]
            y=d/"etc/alsa/conf.d"; y.mkdir(parents=True)
            (y/"unknown.conf").write_text("# not reviewed")
            self.assertStop(c.inspect,"nonempty")
    def test_config_immediately_before_one_open_and_type_before_hw(self):
        log=[]
        class Sym:
            def __init__(self,x): self.x=x
            def __call__(self,*_): return self.x
        class L:
            snd_config_topdir=Sym(b"/usr/share/alsa")
            snd_pcm_type=Sym(9)
        class Base:
            def __init__(self): self.lib=L()
            def call(self,n,f): log.append(n); return f()
            def identity(self,h): log.append("info"); return (1,2,3,1)
            def open(self,hw): log.append("open"); return 0,1
            def start(self,h): log.append("START"); return 0
        class Cfg:
            def __init__(self): self.v=1
            def inspect(self): return self.v
        c=Cfg()
        aa=M["stock_alsa"]({"StockAlsa":Base},c,1,lambda:0,lambda *_:None)
        self.assertEqual(aa.open("hw:1,2,3"),(0,1))
        self.assertStop(lambda:aa.identity(1),"not SND_PCM_TYPE_HW")
        self.assertStop(lambda:aa.start(1),"no still-valid hard watchdog")
        c.v=2
        self.assertStop(lambda:aa.open("hw:1,2,3"),"config drift")
        self.assertEqual(log,["open","snd_pcm_type"])
    def test_executed_watchdog_worker_cutoffs_and_ack(self):
        root=Path(sys.argv[0]).resolve()
        for mode,reason in (("normal",None),("outer","outer-cutoff"),("active","active-cutoff"),("double","duplicate-active-arm")):
            with self.subTest(mode=mode),tempfile.TemporaryDirectory() as p:
                z=[]
                r=M["supervise"]([sys.executable,"-I","-B",str(root),"child",mode],p,
                                 lambda k,**x:z.append((k,x)),total=600000,active=110000)
                self.assertEqual(r["cutoff"],reason)
                raw=(Path(p)/"worker.jsonl").read_text()
                self.assertIn("original fake data",raw)
                if mode=="outer":self.assertNotIn("ARM ACK",raw)
                else:self.assertIn("ARM ACK returned before hypothetical START",raw)
                self.assertEqual(r["cleanupUnproven"],reason is not None)
                self.assertEqual([k for k,_ in z].count("worker-launched"),1)
    def test_exact_child_literal_budgets_and_parser_rejections(self):
        b=M["ChildBudget"](N)
        self.assertStop(lambda:b.next(M["PHASES"][1]),"out-of-order")
        self.assertEqual([b.next(t) for t in M["PHASES"]],[1884,372,372])
        self.assertEqual(b.used,2628)
        self.assertStop(lambda:b.next(M["PHASES"][-1]),"out-of-order")
        for stage in M["PHASES"]:
            t=M["body_for"](N,stage,S["TARGET_TCL"],"proc t064_scope {s} {}")
            c=[l for l in t.splitlines() if "[rp2040.sram read_memory" in l]
            rows=len(N["readPlan"]["idlePrefix"] if stage==Q["IDLE"] else N["readPlan"]["preparedAndRunningPost"])
            self.assertEqual(len(c),2*rows+2+(2 if stage==Q["IDLE"] else 0))
            self.assertNotIn("target/rp2040.cfg",t)
            data=Q["decode"](N,stage,raw_console(stage),1884 if stage==Q["IDLE"] else 372)
            self.assertEqual(data["readBytes"],788 if stage==Q["IDLE"] else 372)
        self.assertStop(lambda:Q["decode"](N,Q["IDLE"],raw_console(Q["IDLE"],tail=True),1884),"attempt not admitted")
        self.assertStop(lambda:Q["decode"](N,Q["IDLE"],raw_console(Q["IDLE"],tail=True),788),"byte scope")
        for mutation,err in (("bad-cookie","cookie"),("prefix-drift","moved"),("loop-extra-tail","order"),
                             ("missing-projection","checkpoints")):
            self.assertStop(lambda:Q["decode"](N,Q["IDLE"],raw_console(Q["IDLE"],wrong=mutation),1884),err)
        self.assertStop(lambda:Q["decode"](N,Q["PREP"],raw_console(Q["PREP"],wrong="actual-alt-drift"),372),
                        "active epoch")
    def test_t087_exact_T090_budgets_prevent_repeat(self):
        class FF(fake["Fake"]):
            def params(self,h):
                a=super().params(h)
                if self.mode!="small-ring": a["buffer"]=32768
                return a
        for case in ("success","small-ring","busy","short","eagain","wrong-post-cookie"):
            f=FF(case)
            z=[]
            r=M["invoke_t087"](N,P,fake["PLAN"]["binding"],f,f,lambda k,**x:z.append((k,x)),
                               reserve=1536,now=f.clock.now)
            self.assertEqual(r["passed"],case=="success")
            self.assertEqual(f.api.count("open"),1)
            self.assertLessEqual(f.api.count("start"),1)
            self.assertLessEqual(f.api.count("read"),1)
            if case in ("small-ring","busy"): self.assertEqual(f.api.count("start"),0)
if __name__=="__main__":
    if len(sys.argv)==5 and sys.argv[1]=="child":
        sys.exit(fake_worker(*sys.argv[2:]))
    unittest.main(verbosity=2)
