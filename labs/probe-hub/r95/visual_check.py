"""Observe a single OLED or strip sequence. Only aggregate differences leave memory."""

import argparse
from datetime import datetime, timezone
import os
from pathlib import Path
import sys
import time
from PIL import Image, ImageChops, ImageStat

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "bringup/update"))
from upload import Client, bridge, check
from links import guard, SN, UIDS


def now():
    return datetime.now(timezone.utc).isoformat(timespec="milliseconds")


frame = Path("/reference/.webcam/latest.jpg")


def read():
    with frame.open("rb") as f:
        ts = os.fstat(f.fileno()).st_mtime
        check(0 <= time.time() - ts < 4, "Camera frame stale")
        return ts, Image.open(f).convert("RGB")


def score(base, s):
    delta = ImageChops.subtract(s, base)
    r, g, b = delta.split()
    mx = ImageChops.lighter(r, ImageChops.lighter(g, b))
    mask = mx.point(lambda x: 255 if x > 45 else 0)
    count = mask.histogram()[-1]
    if count < 2:
        return "dark n=" + str(count)
    rgb = tuple(round(x) for x in ImageStat.Stat(delta, mask).mean)
    pix = mask.load()
    box = mask.getbbox()
    x0, y0, x1, y1 = box
    points = [(x, y) for x in range(x0, x1) for y in range(y0, y1) if pix[x, y]]
    x, y = map(lambda a: round(sum(a) / len(a)), zip(*points))
    return f"bright={count} center={x},{y} bbox={box} dRGB={rgb}"


def run(cmd):
    guard()
    check(cmd in ("OLED", "PIXEL"), "Invalid test")
    with bridge(SN, 2, UIDS[2]) as p:
        c = Client(p, UIDS[2])
        p.write(b"\n")
        time.sleep(0.07)
        p.reset_input_buffer()
        ident = c.line("id")
        check(
            "audio_oe=0" in ident and UIDS[2] in ident and "build=R95g" in ident,
            "Wrong board or firmware",
        )
        last, _ = read()
        time.sleep(0.8)
        t, base = read()
        check(t > last, "Camera stalled")
        last = t
        guard()
        t0 = time.time()
        try:
            p.timeout = 0.02
            p.write((cmd + "\n").encode())
            end = time.monotonic() + (6 if cmd == "OLED" else 9)
            while time.monotonic() < end:
                guard()
                if p.in_waiting:
                    print(now(), p.readline().strip())
                stamp, img = read()
                if stamp > last:
                    print(
                        now(),
                        round(stamp - t0, 2),
                        "age",
                        round(time.time() - stamp, 3),
                        score(base, img),
                    )
                    last = stamp
                time.sleep(0.05)
        finally:
            p.write(b"!\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("test", choices=["OLED", "PIXEL"])
    run(parser.parse_args().test)
