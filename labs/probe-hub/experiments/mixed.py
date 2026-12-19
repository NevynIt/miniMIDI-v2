"""Start B and C as listeners before A enables the shared clock."""

from run import session, ask, check, time, sys
import pc, re, signal
from concurrent.futures import ThreadPoolExecutor


def arm(ps):
    for i in (2, 3, 1):
        check(ask(ps[i], "arm 48000 7").startswith("ARM"), "Cannot arm")


def stop(ps):
    for i in (1, 2, 3):
        try:
            ask(ps[i], "stop")
        except Exception as e:
            print("STOP FAILED", i, e)


def stats(ps):
    good = True
    for i in (1, 2, 3):
        s = ask(ps[i], "stats")
        rows = re.findall(r"frames=(\d+) bad=(\d+) seq=(\d+) lost=(\d+)", s)
        good &= (
            len(rows) == 2
            and "hz=48000 " in s
            and "fifo=00000000" in s
            and all(int(n) > 0 and b == q == l == "0" for n, b, q, l in rows)
        )
    print("All six clean", good)
    return good


def recovery(ps):
    a, b, c = ps.values()
    arm(ps)
    time.sleep(0.5)
    stats(ps)
    t = time.monotonic()
    ask(a, "stop")
    time.sleep(0.03)
    ask(b, "info")
    ask(c, "info")
    arm(ps)
    print("clock pause to rearm ms", round(1000 * (time.monotonic() - t), 2))
    time.sleep(0.5)
    stats(ps)
    t = time.monotonic()
    ask(b, "restart")
    time.sleep(0.4)
    b.reset_input_buffer()
    ask(b, "info")
    ask(a, "stats")
    ask(c, "stats")
    stop(ps)
    arm(ps)
    print("restart to rearm ms", round(1000 * (time.monotonic() - t), 2))
    time.sleep(0.5)
    stats(ps)
    stop(ps)
    ask(b, "device")


def load(ps, usb_loop, duration):
    a, b, c = ps.values()
    with ThreadPoolExecutor(2) as pool:
        trial = pool.submit(ask, c, "iso 3 " + str(duration), duration / 1000 + 3)
        pc_phrase = pool.submit(pc.test, 1000)
        if usb_loop:
            ask(a, "loop 1000", 5)
        pc_phrase.result()
        trial.result()
    ask(a, "usb")
    ask(b, "usb")


def mix(ps, seconds, usb_loop):
    a, b, c = ps.values()
    check("show 1" in ask(b, "show"), "Display")
    ask(a, "usb")
    ask(b, "usb")
    ask(c, "tree")
    start = time.monotonic()
    arm(ps)
    ask(b, "beat")
    ask(a, "record")
    time.sleep(0.4)
    ask(a, "replay")
    stats(ps)
    pc.test(500)
    if usb_loop:
        ask(a, "loop 500", 5)
    stats(ps)
    load(ps, usb_loop, 5000)
    stats(ps)
    ask(c, "pad 7 21")
    time.sleep(3)
    ask(c, "pad 7 0")
    ask(a, "usb")
    ask(b, "usb")
    ask(c, "tree")
    stats(ps)
    if seconds:
        start = time.monotonic()
        turn = 0
        while time.monotonic() - start < seconds:
            time.sleep(min(60, max(0, seconds - (time.monotonic() - start))))
            turn += 1
            print("elapsed", round(time.monotonic() - start, 3))
            if not stats(ps):
                break
            ask(a, "record")
            pc.test(256)
            if usb_loop:
                ask(a, "loop 100")
            if turn % 5 == 1:
                load(ps, usb_loop, 3000)
            time.sleep(0.06)
            ask(a, "replay")
        stats(ps)
        print("duration", round(time.monotonic() - start, 2))
    ask(a, "usb")
    ask(b, "usb")
    ask(c, "tree")


if __name__ == "__main__":
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(1))
    with session() as ps:
        try:
            if sys.argv[1] == "recovery":
                recovery(ps)
            else:
                mix(ps, int(sys.argv[1]), "loop" in sys.argv)
        finally:
            stop(ps)
            ask(ps[2], "clear")
