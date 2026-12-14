#!/usr/bin/env python3
"""Socket model from the exact T043 fixture; no real sysfs/dev/netlink."""
import importlib.util
import json
import os
from pathlib import Path
from types import SimpleNamespace
import threading
import unittest
from unittest.mock import patch

here=Path(__file__).resolve().parent
def mod(p,n):
    s=importlib.util.spec_from_file_location(n,p)
    m=importlib.util.module_from_spec(s)
    s.loader.exec_module(m)
    return m

a=mod(here/"t058-liveness.py","t058")
f=mod(here/"t043-selftest.py","model_only")
root=Path(os.environ["TINYRIG_SHARED"])/"builder"
build=Path(os.environ["T058_BUILD"])
args=SimpleNamespace(release=here/"T023-release.json",oracle=here/"T023-oracle.json",
                     amend_release=here/"T042-release.json",amend_json=here/"T042-J2-v1.json",amend_doc=here/"T042-J2-v1.md",
                     manifest=root/"T057-907b644dc8dd-build-manifest.json",descriptors=build/"linked-usb-descriptors.bin")
base=f.a
spec,desc=a.inputs(base,args)
orig=spec["steps"]
f.SPEC=dict(spec,steps=orig[:orig.index("MIDI TX 9F3213")+1])


class Case(unittest.TestCase):
    def run_model(self,scenario,peer_case):
        p=a.new_plan(base,dict(candidate=dict(a.CANDIDATE),profile=dict(a.PROFILE),
                                generation=dict(a.PROFILE,bus=3,address=65),
                                refs=dict(buildLoad="offline only",linkedResetProof="offline only",oracle="frozen synthetic",
                                          loadLifecycleControl=None,hostEvents=None,hostCoverage=None)),spec,desc)
        r=base.empty_receipt()
        parent=a.observer(base,desc,f.SyntheticBackend)
        class Model(parent):
            def passive_fresh(self,actual):
                return dict(localParent=actual,descriptorHex=desc.hex(),strings={"0":{"actualHex":"446961676e6f73746963730a"},
                            "2":{"actualHex":"4d757369630a"}},passiveOnly=True,offlineOnly=True)
            def virtual_sysfs(self):
                loc=super().virtual_sysfs()
                if scenario=="no-return" and self.cut_at is not None and loc.get("inode")==882:
                    return dict(state="absent")
                return loc
        b=Model(r,self,False,peer_case)
        if scenario=="no-return":
            p["bounds"]=dict(p["bounds"],addUs=180000)
        errors=[]
        th=threading.Thread(target=f.virtual_device,args=(p,b,errors,peer_case),daemon=True)
        th.start()
        with patch.object(base,"active_sysfs",b.virtual_sysfs), patch.object(base,"zero_probe",lambda:b.zero):
            a.execute(base,p,spec,b,r)
        th.join(3.2)
        self.assertFalse(th.is_alive())
        self.assertEqual(errors,[])
        self.assertFalse(r["completeTrafficLocal"])
        self.assertEqual(len(r["epochs"]),1)
        self.assertEqual(r["postCutAppWrites"],0)
        self.assertFalse(r["normalJ4Attempted"])
        self.assertFalse(any(f["stage"]=="J4" or f["epoch"]!=1 for f in r["frames"]))
        return p,r

    def test_exact_wait_ready_and_passive_return(self):
        p,r=self.run_model("return","wait-ready")
        self.assertEqual(r["hostLiveness"],"DEPARTURE_AND_FRESH_CONFIGURED_PARENT",r["errors"])
        self.assertTrue(r["oldPrefixMatched"])
        self.assertEqual(r["j2Ready"]["winner"],2)
        self.assertEqual(len(r["frames"]),18)
        self.assertEqual(r["cut"]["markerFrame"],17)
        self.assertTrue(r["cut"]["fresh"]["passiveOnly"])
        self.assertEqual(len(r["snapshotsDecoded"]),4)
        self.assertEqual(r["lifecycle"]["qualification"],"unqualified")
        if w:=os.environ.get("T058_SAMPLE"):
            Path(w).write_text(json.dumps(dict(kind="plan",plan=p,offlineOnly=True),separators=(",",":"))+"\n"+
                               json.dumps(dict(r,offlineOnly=True),separators=(",",":"))+"\n")

    def test_no_return_stays_negative_without_new_open(self):
        _,r=self.run_model("no-return","positive")
        self.assertEqual(r["hostLiveness"],"DEPARTED_NO_CONFIGURED_RETURN",r["errors"])
        self.assertTrue(r["oldPrefixMatched"])
        self.assertIn("oldClosedUs",r["cut"])
        self.assertNotIn("fresh",r["cut"])

    def test_wrong_readiness_stops_before_marker(self):
        _,r=self.run_model("precut-invalid","wrong-tag")
        self.assertEqual(r["hostLiveness"],"STOPPED_ON_GUARD_OR_IO")
        self.assertFalse(r["oldPrefixMatched"])
        self.assertNotIn("markerFrame",r["cut"])
        self.assertEqual(r["j2Ready"]["result"],"INVALID")


if __name__=="__main__":
    unittest.main(verbosity=2)
