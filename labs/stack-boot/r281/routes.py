"""R271 protocol with R281 reservation. Requires installed bench and explicit invocation."""

import sys, subprocess
from pathlib import Path

H = Path("/workspace/labs/probe-hub/labs/probe-hub/bringup")
sys.path[:0] = [str(H.parent / "build/pytools"), str(H), "/mnt/data/Firmware/R271"]
import route as r


def guard():
    if (
        not __debug__
        or (r.R / "FIRMWARE-STOP").exists()
        or "Active R281 by stack-boot (af359f58c12b)"
        not in subprocess.check_output(
            ["python3", r.R / "rounds.py", "status"], text=True
        ).splitlines()
    ):
        raise RuntimeError("No reservation")
    for path, uid, _ in r.routes.values():
        assert r.attr(r.SYS / path, "serial") == uid


r.guard = guard
if __name__ == "__main__":
    for s in (2, 4):
        with r.route(s) as p:
            if s == 4:
                print(
                    [
                        hex(p.mem(i))
                        for i in [
                            0x40014004,
                            0x4001400C,
                            0x40034018,
                            0x40034024,
                            0x40034028,
                            0x4003402C,
                            0x40034030,
                        ]
                    ]
                )


def consoles():
    import serial, time

    guard()
    for s, cmd in [(2, b"id\nband\nstate\n"), (4, b"id\nping r281\n")]:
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
