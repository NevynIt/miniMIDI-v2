"""Silent A → B/C → A event returns. Use after starting both host paths."""

import time
from mixed import load, stats, stop
from run import ask, check, session


def trial(ps, lead, kind):
    a, b, c = ps.values()
    print("TRIAL", lead, kind)
    try:
        for i in (2, 3, 1):
            check(ask(ps[i], f"stamp {lead}").startswith("ARM"), "Cannot arm")
        time.sleep(0.5)
        if kind.startswith("usb"):
            if kind == "usb+pixels":
                ask(b, "beat")
            load(ps, True, 3000)
        elif kind == "sliced-screen":
            ask(b, "slicedshow")
        elif kind == "sliced-i2c":
            ask(a, "slicedscan")
        elif kind == "screen":
            ask(b, "show")
        elif kind == "i2c":
            ask(a, "scan 100000 10")
        else:
            time.sleep(1)
        time.sleep(0.25)
        stats(ps)
        for p in (a, b, c):
            print(ask(p, "timing", show=False))
    finally:
        stop(ps)
        ask(b, "clear")


if __name__ == "__main__":
    with session() as ps:
        a, b, c = ps.values()
        check("peer=0" in ask(a, "usb"), "B missing")
        check("mount=1" in ask(b, "usb"), "B not mounted")
        check("001f:0b21" in ask(c, "tree"), "Audio adapter missing")
        for lead in (4, 8, 32, 96):
            trial(ps, lead, "idle")
        for lead in (8, 32, 96):
            trial(ps, lead, "usb+pixels")
        trial(ps, 96, "screen")
        trial(ps, 96, "i2c")
        trial(ps, 96, "sliced-screen")
        trial(ps, 96, "sliced-i2c")
        trial(ps, 96, "idle")
