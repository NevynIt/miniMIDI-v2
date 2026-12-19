"""Local R02 operator only. Based on Probe Hub run.py and R30 rig.py at 944f99f."""
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
HUB = ROOT.parent / "probe-hub"
sys.path[:0] = [str(HUB / "host"), str(HUB / "experiments")]
from bench import BOARDS, PROBE, WORKBENCH, bridge
from link import Control, choose, discover, fields, lock, check
from run import status, slow, identity, ask
import target

def bench_adapter(sn, debug=False):
    # Avoid probing the audio device with the CMSIS-DAP backend. With both
    # connected, unrestricted OpenOCD 0.12.0 crashed inside libusb_exit.
    return slow(sn, debug) + ["-c", "cmsis_dap_vid_pid 0x2e8a 0x000c; cmsis_dap_backend usb_bulk; adapter usb location 3-1"]


target.ocd_args = bench_adapter
SILENT = HUB / "artifacts/probe-hub-workbench.uf2"
TRIAL = ROOT / "build/bench/r02.uf2"
PREVIOUS = ROOT / "build/previous/r02.uf2"
REGISTRY = target.STATE / (PROBE + ".slots.json")
QUEUE = ROOT.parent / "orchestration/rounds/rounds.py"


def guard():
    claim = os.environ.get("R02_CLAIM")
    check(claim and f"Active R02 by audio-buffers ({claim})" in
          subprocess.check_output([sys.executable, QUEUE, "status"], text=True).splitlines(),
          "Need the active R02 claim and separate bench assignment")
    check(json.loads(REGISTRY.read_text()) == {str(i): b[2] for i, b in BOARDS.items()},
          "Unexpected slot registry")
    for path in ("/proc/net/tcp", "/proc/net/tcp6"):
        check(not any(r.split()[1].endswith(":1FB1") and r.split()[3] == "0A"
                      for r in Path(path).read_text().splitlines()[1:]), "Operator service up")


def device():
    guard()
    return choose(discover(), PROBE)


def pins(c):
    status(c)
    check(fields(c.ask("INFO"))["profile"] == "bench", "Wrong profile")
    for i, b in BOARDS.items():
        p = fields(c.ask(f"PINS {i}"))
        check(tuple(int(p[k]) for k in ("swclk","swdio","tx","rx")) == b[3]
              and p["run_enabled"] == "0", "Unexpected pins")


def payload(path):
    raw = target.target_image(path)
    check(raw == target.target_image(path.with_suffix(".elf")), "ELF mismatch")
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    if path == SILENT:
        check(WORKBENCH == "01604f693d9d" and
              digest == "a24b2616d51f8cf846436988ab9f45d086dbec57036b73c0a6ae242bef622c30"
              == Path(str(path)+".sha256").read_text().strip(), "Wrong handback")
    else:
        check(path in (TRIAL, PREVIOUS) and b"R02 idle" in raw and
              all(b[2].encode() in raw for b in BOARDS.values()), "Wrong fixture")
    print(path.name,digest)
    return raw


def verify(d,fd,i,path):
    image = payload(path)
    with Control(d,2) as c:
        pins(c)
        with bridge(d,c,i) as port:
            identity(d,i,port)
            if path != SILENT:
                check(ask(port,"info").startswith(f"R02 idle {BOARDS[i][0]} {BOARDS[i][2]} hz=120000000"), "Wrong build")
    with tempfile.TemporaryDirectory() as tmp, target.Route(d,fd,15,i).owned() as r:
        cmd = f"dump_image {tmp}/app 0x10000000 {len(image)}; dump_image {tmp}/io 0x40014090 24"
        cmd += f"; dump_image {tmp}/pio 0x50200000 4; dump_image {tmp}/tdm 0x50300000 4"
        if path == SILENT:
            cmd += f"; dump_image {tmp}/one 0x20040000 88; sleep 40; dump_image {tmp}/two 0x20040000 88"
        r.call(cmd)
        check(Path(tmp,"app").read_bytes()==image, "Flash differs")
        check(not any(v & 0x2000 for v in struct.unpack("<6I",Path(tmp,"io").read_bytes())[::2]), "GP18-20 active")
        for p in ("pio","tdm"):
            check(not (int.from_bytes(Path(tmp,p).read_bytes(),"little")&15), f"{p} active")
        if path == SILENT:
            beats = []
            for part in ("one","two"):
                magic,_,beat,_,_,_,_,_,uid,tag=struct.unpack("<8I8s48s",Path(tmp,part).read_bytes())
                check(magic==0x48554231 and uid.hex().upper()==BOARDS[i][2] and
                      tag.split(b"\0")[0].decode()==f"web-{BOARDS[i][0]}-{WORKBENCH}", "Silent state mismatch")
                beats.append(beat)
            check(beats[0]!=beats[1], "Heartbeat stopped")
            print("heartbeat",*beats)
        print("verified", i,len(image),"bytes, GP18-20 and PIO idle")


def operate(action, slots="312"):
    check(action in ("baseline","install","ready","replace","restore"),"Unknown action")
    check(slots and set(slots)<=set("123") and len(set(slots))==len(slots),"Invalid slot")
    d=device()
    payload(SILENT)
    old = {"baseline":SILENT,"install":SILENT,"replace":PREVIOUS}.get(action,TRIAL)
    new = {"install":TRIAL,"replace":TRIAL,"restore":SILENT}.get(action)
    if new:
        payload(new)
    with lock(PROBE) as fd:
        for i in map(int,slots):
            verify(d,fd,i,old)
        if new:
            for i in map(int,slots):
                guard()
                with Control(d,2) as c:
                    pins(c)
                    with bridge(d,c,i) as p:
                        identity(d,i,p)
                with target.Route(d,fd,45,i).owned() as r:
                    print(r.flash(new))
                time.sleep(0.5)
                verify(d,fd,i,new)
        with Control(d,2) as c:
            pins(c)
            print(c.ask("STATUS"))
            for i in BOARDS:
                print(c.ask(f"DIAG {i}"))


if __name__=="__main__":
    operate(*sys.argv[1:])
