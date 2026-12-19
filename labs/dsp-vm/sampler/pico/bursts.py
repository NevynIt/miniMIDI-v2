"""Measure single-sector and multi-block read-ahead without changing the set."""

from perform import *

with run() as port:
    cid = mount(port)
    print(request(port, "speed"))
    stage(port, BUILD / "bank2.mmi", cid)
    for i in range(5):
        for mode in [1, 0] if i % 2 == 0 else [0, 1]:
            check(request(port, f"burst {mode}") == "ok", "SD mode")
            print("burst", mode)
            for k in (1, 2, 3, 4):
                result = play(port, 0, 60, k, 640, 3)
                if i == 0:
                    _, n, total = request(port, "trace").split()
                    times = [int(receive(port)) for _ in range(int(n))]
                    print("latency", mode, k, total, *times, flush=True)
            play(port, 0, 60, 1, 1125, 47)
            play(port, 0, 60, 1, 1125, 15)
            play(port, 0, 60, 6, 640, 3)
            print(request(port, "stats"))
    port.timeout = 120
    print(request(port, "verify"))
    print(request(port, "stats"))
