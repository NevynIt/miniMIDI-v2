#!/usr/bin/env python3
"""Offline dummy processes only: normal and bounded blocked statuses."""
import json,runpy,sys,tempfile
from pathlib import Path
run=runpy.run_path(str(Path(__file__).with_name("t125-launch.py")))["owner_once"]
for timeout,formula in ((False,'print("mock done",flush=True)'),(True,'import time; print("in mock blocked ioctl",flush=True); time.sleep(2)')):
    with tempfile.TemporaryDirectory() as d:
        p=Path(d)
        r=run([sys.executable,"-I","-B","-c",formula],p,seconds=.20 if timeout else 1)
        x=json.loads((p/"owner-status.json").read_text())
        assert (r,x["timedOut"],x["rc"])==((1,True,-9) if timeout else (0,False,0))
        assert x["exitEffectsMayBeUnobserved"] and not x["explicitReleaseOrRebind"]
        assert (p/"collector.jsonl").read_text().startswith("in mock" if timeout else "mock")
        try: run([sys.executable,"-c",'raise AssertionError("must not run")'],p,seconds=1)
        except FileExistsError: pass
        else: raise AssertionError("opened a second worker in prepared job directory")
