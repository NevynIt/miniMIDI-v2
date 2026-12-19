"""Drums, a compact loop and velocity layers from a large GM bank."""

from perform import *


def trace(port):
    _, n, total = request(port, "trace").split()
    times = [int(receive(port)) for _ in range(int(n))]
    print("latency", total, *times, flush=True)


with run() as port:
    cid = mount(port)
    print(request(port, "speed"))
    suite = BUILD / "suite.mmi"
    base = int.from_bytes((BUILD / "cross.mmi").read_bytes()[14:16], "little")
    check(
        int.from_bytes(suite.read_bytes()[14:16], "little") == base + 3,
        "Requires GM kit, organ and piano",
    )
    stage(port, suite, cid)
    for i in range(5):
        play(port, base, 36, 1, 1504, 71)
        play(port, base + 1, 60, 1, 1500, 3)
        for k in (1, 2, 4):
            play(port, base + 2, 60, k, 640, 35)
            if i == 0:
                trace(port)
    for j in range(base):
        a, b = [play(port, j, 60, 1, 400, flag) for flag in (1, 0)]
        check(a["pcm"] == b["pcm"], "Extent mismatch")
    print(request(port, "stats"))
