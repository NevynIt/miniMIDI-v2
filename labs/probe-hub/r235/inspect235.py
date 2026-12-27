"""Only for the live R235 reservation on the verified R9 rig."""

import sys, subprocess, json, hashlib, time
from pathlib import Path

F = Path("/mnt/data/Firmware")
sys.path.insert(0, str(F / "R275"))
import routes
from routes import r


def guard():
    status = subprocess.check_output(
        ["python3", r.R / "rounds.py", "status"], text=True
    ).splitlines()
    if (
        not __debug__
        or (r.R / "FIRMWARE-STOP").exists()
        or "Active R235 by probe-hub (5de4bcffe449)" not in status
    ):
        raise RuntimeError("No R235 reservation")
    for slot, (path, uid, _) in r.routes.items():
        assert r.attr(r.SYS / path, "serial") == uid
        profile = json.loads((F / "R271/profile.json").read_text())["targets"][
            "cortex-m33" if slot == 2 else "cortex-m0plus"
        ]
        assert (
            hashlib.sha256((F / f"R271/p{slot}.json").read_bytes()).hexdigest()
            == profile["traceSha256"]
        )
    assert r.attr(r.SYS / "7-1", "serial") == r.SN


r.guard = routes.guard = guard
if __name__=="__main__":
    import serial
    guard()
    for slot,query in [(2,b"id\ntree\npanel\nband\niso\n"),(4,b"id\nping r235\n")]:
        path,uid,_=r.routes[slot]
        ports=list(r.SYS.glob(path+":*/tty/ttyACM*"))
        assert len(ports)==1
        with serial.Serial('/dev/lab-serial/'+ports[0].name,115200,timeout=.35,exclusive=True) as f:
            time.sleep(.1)
            f.reset_input_buffer()
            f.write(query)
            msg=f.read(4096).decode()
            print(path,msg)
            assert uid in msg
            if slot==2:
                assert all(x in msg for x in ('audio_oe=0 sd_oe=0','playing=0','mute=1','active=0','alt=0'))
        with r.route(slot) as p:
            assert p.mem(0xe000ed08)==0x20000000
            if slot==2:
                for i in [14,16,17,36,37]:
                    print('GP',i,'status',hex(p.mem(0x40028000+i*8)),'ctrl',hex(p.mem(0x40028004+i*8)),'pad',hex(p.mem(0x40038004+i*4)))
                print('USB main',hex(p.mem(0x50110040)),'power',hex(p.mem(0x50110078)),'PIO0 ctrl',hex(p.mem(0x50200000)))
