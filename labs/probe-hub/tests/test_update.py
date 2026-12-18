from pathlib import Path
import tempfile
import unittest
from link import USB, Error, lock, choose
from update import Updater, image, validate

SN="1111222233334444"
HUB=USB("3-2","3","4",SN,"hub",("ctl","a","b","c"))
ROM=USB("3-2","3","5","ROM","rom")
OTHER=ROM._replace(path="3-4",addr="8")
PLAN=image("artifacts/zero/probe-hub-zero-rescue.uf2")


class TestUpdate(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.devices=[HUB,OTHER]
        self.calls=[]
        self.tag=PLAN[0]
        self.result="ok"
        self.u=Updater(SN,4,.01,lambda:self.devices,self.runner,lambda d,t:self,Path(self.tmp.name))

    def __enter__(self): return self
    def __exit__(self,*args): pass
    def ask(self,line):
        if line=="STATUS": return "OK STATUS active=0 slot=0 queued=0 pending=0"
        if line=="BOOTSEL":
            self.devices=[ROM,OTHER]
            return "OK BOOTSEL serial="+SN
        if line=="VERSION": return "OK VERSION version=0.1 build="+self.tag
        if line=="SELFTEST": return "OK SELFTEST"
        raise AssertionError(line)

    def runner(self,args,fd,t):
        if args[1]=="version": return "picotool v2.1.1 (Linux)"
        self.assertEqual(args[-6:],["--bus","3","--address","5","--ser",SN])
        self.calls.append(args[1])
        if args[1]=="info":
            if self.result=="swap": self.devices=[OTHER]
            return "RP2040 Flash ID: 0x"+(SN if self.result!="wrong" else "0"*16)
        self.assertEqual(Path(args[4]).read_bytes(),PLAN[1])
        if self.result=="interrupt": raise Error("host gone")
        self.devices=[HUB._replace(addr="6"),OTHER]
        return "ok"

    def test_normal(self):
        self.u.start(HUB,plan=PLAN)
        self.assertIn("verified",self.u.finish(PLAN))
        self.assertEqual(self.calls,["info","load"])

    def test_unrelated_only(self):
        self.u.start(HUB)
        self.devices=[OTHER]
        with self.assertRaises(Error): self.u.finish(PLAN)
        self.assertFalse(self.calls)

    def test_ambiguous(self):
        self.u.start(HUB)
        for devices in ([ROM,ROM],[ROM,OTHER._replace(addr="5")],[ROM,HUB._replace(path="3-6")],
                        [ROM._replace(addr="4")],[ROM._replace(bus="4")]):
            self.devices=devices
            with self.assertRaises(Error): self.u.finish(PLAN)
            self.assertFalse(self.calls)

    def test_changed_before_load(self):
        for fault in ("wrong","swap"):
            self.setUp()
            self.u.start(HUB)
            self.result=fault
            with self.assertRaises(Error): self.u.finish(PLAN)
            self.assertEqual(self.calls,["info"])

    def test_interrupted(self):
        self.u.start(HUB)
        self.result="interrupt"
        with self.assertRaises(Error): self.u.finish(PLAN)
        self.assertEqual(self.calls,["info","load"])
        self.devices=[OTHER]
        with self.assertRaises(Error): self.u.finish(PLAN,True)
        self.assertEqual(len(self.calls),2)
        self.result="ok"
        self.devices=[ROM,OTHER]
        self.assertIn("verified",self.u.finish(PLAN,True))
        self.assertEqual(self.calls,["info","load","info","load"])

    def test_bad_return(self):
        self.u.start(HUB)
        self.tag="unexpected"
        with self.assertRaises(Error): self.u.finish(PLAN)
        self.assertEqual(self.u.record["stage"],"written")

    def test_owner(self):
        with lock(SN), self.assertRaises(Error), lock(SN):
            self.fail()
        with self.assertRaises(Error): choose([HUB,HUB])
        with self.assertRaises(Error): choose([HUB,HUB._replace(serial="F"*15+"1")])

    def test_bad_uf2(self):
        blob=PLAN[1]
        for offset in (0,8,12,16,20,24,28,508,512+12):
            malformed=bytearray(blob)
            malformed[offset]^=1
            with self.assertRaises(Error): validate(malformed)
        with self.assertRaises(Error): validate(blob[:-512])
        with self.assertRaises(Error):
            validate(Path("artifacts/baseline/debugprobe-v2.3.1-pico.uf2").read_bytes())

