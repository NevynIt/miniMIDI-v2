"""Offline contract checks, including negative proofs. No access to /sys or /dev."""
import json
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
from types import SimpleNamespace
from unittest.mock import patch

from compare import compare, Trace
from take import ROOT, STOP, resolve


def rejects(op, message):
    try:
        op()
    except (RuntimeError, ValueError) as err:
        if message not in str(err):
            raise
        return
    raise AssertionError("checker accepted " + message)


def nodes(work):
    # Synthetic sysfs, class symlinks, Unix device numbers and private IDs.
    root, sysfs, dev = work / "pins", work / "sys", work / "dev"
    root.mkdir()
    (root / "expected.json").write_text(json.dumps(dict(A="ALPHA", C="CHARLIE")))
    character = {}
    for idx, (role, port, serial) in enumerate([("A", "5-1", "ALPHA"), ("C", "7-1", "CHARLIE")]):
        base = sysfs / "bus/usb/devices" / port
        base.mkdir(parents=True)
        (base / "idVendor").write_text("cafe")
        (base / "idProduct").write_text(f"71{ord(role):02x}")
        (base / "serial").write_text(serial)
        (root / role).mkdir()
        for directory in (root / role, base):
            filename = "descriptors" if directory == base else "descriptors.bin"
            (directory / filename).write_bytes((ROOT / role / "descriptors.bin").read_bytes())
        for name in (f"card{idx}", f"midiC{idx}D0", f"pcmC{idx}D0p", f"pcmC{idx}D0c",
                     f"controlC{idx}", f"ttyACM{idx}"):
            tty = name.startswith("tty")
            folder = "tty" if tty else "sound"
            destination = base / "fake" / name
            destination.mkdir(parents=True)
            link = sysfs / "class" / folder / name
            link.parent.mkdir(exist_ok=True, parents=True)
            link.symlink_to(destination)
            node = (dev if tty else dev / "snd") / name
            if tty and role == "C":
                node = dev / "lab-serial" / name
            num = len(character)
            (destination / "dev").write_text(f"116:{num}")
            character[node] = SimpleNamespace(st_mode=stat.S_IFCHR, st_rdev=os.makedev(116,num))

    original = Path.stat
    def device_stat(path, *args, **kwargs):
        if path in character:
            return character[path]
        return original(path,*args,**kwargs)

    def verify(role="A", port="5-1"):
        return resolve(role,port,sysfs,dev,root)
    with patch.object(Path, "stat", device_stat):
        assert verify() == (dev / "ttyACM0","0")
        assert verify("C","7-1") == (dev / "lab-serial/ttyACM1","1")
        rejects(lambda: verify("C"), "idProduct")
        rejects(lambda: verify("A","../etc"), "physical USB path")
        a = sysfs / "bus/usb/devices/5-1"
        (a/"serial").write_text("CHARLIE")
        rejects(verify, "serial")
        (a/"serial").write_text("ALPHA")
        (a/"fake/pcmC0D0c/dev").write_text("116:99")
        rejects(verify, "device number")
        (a/"descriptors").write_bytes(b"")
        rejects(verify, "descriptor")
    print("Mock sysfs · two unique CDC/MIDI/PCM paths. Rejected role swap, path, serial, device number and descriptor mismatches.")


def trial(work,run,options):
    if os.path.lexists(STOP):
        sys.exit("STOP")
    processes = []
    for role in "CA":
        processes.append(subprocess.Popen([sys.executable,"-B","r127/take.py",role,str(run),
                                           *options.split(),"--dir",work]))
    for p in processes:
        assert p.wait(timeout=12) == 0
    a,c = [Trace(work / f"{run}-{role}") for role in "AC"]
    assert a.kind == c.kind == "MODEL"
    summaries=compare(a,c,True)
    # Separate hosts can still time two submissions on the same local desk.
    assert all(" ms " not in s.split(" · MIDI minus PCM submit")[0] for s in compare(a,c,False))
    print(run,options,"·",*summaries,sep="  ")
    return a,c


def negatives(a,c):
    def check(message):
        rejects(lambda: compare(a,c,True),message)
    good = a.rx
    a.rx = good[:200001]+bytes([good[200001]^1])+good[200002:]
    check("PCM mismatch")
    a.rx = good[:700000]+bytes(4)+good[700000:-4]
    check("timing slip")
    a.rx = a.tx
    check("missing/wrong marker")
    a.rx = good
    midi = a.by["N"]
    a.by["N"] = midi[:1]+midi[2:]
    check("MIDI missing")
    a.by["N"] = midi[:1]+midi
    check("MIDI missing")
    a.by["N"] = midi
    c.run = "2"
    check("different run")
    print("Rejected one-bit leakage, one-frame slip, local echo, missing release, duplicate strike and mixed runs.")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir=ROOT) as folder:
        work = Path(folder)
        nodes(work)
        for n,option in enumerate(("straight midi","straight midi --cut","straight A","straight C",
                                   "straight both","swap both","left both","right both","mix both",
                                   "straight both --long","onset both"),start=101):
            a,c=trial(work,n,option)
            if option=="onset both":
                assert all("-144/-144/-144" in s for s in compare(a,c,True))
                r=bytearray(a.rx)
                r[4*(a.by["P"][0][0]+37*48+480-144)+2]^=1
                a.rx=bytes(r)
                rejects(lambda: compare(a,c,True), "wrong or partial rim")
                print("Rejected a damaged rim in the right capture channel.")
            if option=="left both":
                negatives(a,c)
            if option.endswith("--cut"):
                a.by["N"].pop()
                rejects(lambda: compare(a,c,True), "MIDI missing")
                print("Rejected missing all-sound-off on client loss.")
