"""Rehearse the same GM set with broad attacks, no knowledge of the performance."""

from perform import *

with run() as port:
    cid = mount(port)
    print(request(port, "speed"))
    check(request(port, "burst 1") == "ok", "SD mode")
    suite = BUILD / "suite.mmi"
    base = int.from_bytes((BUILD / "cross.mmi").read_bytes()[14:16], "little")
    check(
        int.from_bytes(suite.read_bytes()[14:16], "little") == base + 3,
        "Requires GM kit, organ and piano",
    )
    stage(port, suite, cid)
    broad = 3 + 128 + 512
    for i in range(5):
        play(port, base, 36, 1, 1504, broad + 4 + 64 + 256)
        play(port, base + 1, 60, 1, 1500, broad)
        for k in (1, 2, 4):
            play(port, base + 2, 60, k, 640, broad)
    for j in range(base):
        a, b = [play(port, j, 60, 1, 400, flag) for flag in (1, 0)]
        check(a["pcm"] == b["pcm"], "Extent mismatch")
    print(request(port, "stats"))
