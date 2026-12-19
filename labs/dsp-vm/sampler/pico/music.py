"""Interleaved dry, cached, VM and polyphony tests. Play the exact same banks for every trial."""

from perform import *

with run() as port:
    cid = mount(port)
    print(request(port, "speed"))
    stage(port, BUILD / "bank2.mmi", cid)
    for i in range(5):
        for bank, key in [(0, 60), (1, 75)]:
            for flags in [1, 0, 3, 7] if i % 2 else [0, 1, 7, 3]:
                play(port, bank, key, 1, 640, flags)
        play(port, 0, 60, 1, 1125, 15)
        for k in [2, 3, 4, 6, 8]:
            play(port, 0, 60, k, 640, 3)
    print(request(port, "stats"))
    port.timeout = 120
    print(request(port, "verify"))
    print(request(port, "stats"))
