"""Compare general attack preparation to a known upcoming cue."""

from perform import *

with run() as port:
    cid = mount(port)
    print(request(port, "speed"))
    stage(port, BUILD / "bank2.mmi", cid)
    for i in range(5):
        for cue in [0, 32] if i % 2 else [32, 0]:
            play(port, 0, 60, 1, 1125, 15 + cue)
            for keys in [3, 4, 6]:
                play(port, 0, 60, keys, 640, 3 + cue)
    print(request(port, "stats"))
