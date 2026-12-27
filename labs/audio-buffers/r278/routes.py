"""R271 protocol with R278 reservation. Requires installed bench and explicit invocation."""

import sys, subprocess
from pathlib import Path

H = Path("/workspace/labs/probe-hub/labs/probe-hub/bringup")
sys.path[:0] = [str(H.parent / "build/pytools"), str(H), "/mnt/data/Firmware/R271"]
import route as r


def guard():
    if (
        not __debug__
        or (r.R / "FIRMWARE-STOP").exists()
        or "Active R278 by audio-buffers (0e9f9f7a3ae6)"
        not in subprocess.check_output(
            ["python3", r.R / "rounds.py", "status"], text=True
        ).splitlines()
    ):
        raise RuntimeError("No reservation")
    for path, uid, _ in r.routes.values():
        assert r.attr(r.SYS / path, "serial") == uid


r.guard = guard
if __name__=="__main__":
 for s in (2,4):
  with r.route(s) as p:
   base=0x40028000 if s==2 else 0x40014000
   for pin in (4,5,6,8,9):
    print(pin,hex(p.mem(base+8*pin)),hex(p.mem(base+8*pin+4)))
   print("VTOR",hex(p.mem(0xe000ed08)))
def consoles():
    import serial, time

    guard()
    for s, cmd in [(2, b"id\nband\niso\n"), (4, b"id\nping r278\n")]:
        path, uid, _ = r.routes[s]
        names = list(r.SYS.glob(path + ":*/tty/ttyACM*"))
        assert len(names) == 1
        with serial.Serial(
            "/dev/lab-serial/" + names[0].name, 115200, timeout=0.25, exclusive=True
        ) as f:
            time.sleep(0.1)
            f.reset_input_buffer()
            f.write(cmd)
            reply = f.read(4096)
            print(reply.decode())
            assert uid.encode() in reply
