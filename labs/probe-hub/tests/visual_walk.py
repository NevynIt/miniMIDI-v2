"""Assigned workbench only. Observe fresh JPEGs, retaining only optical statistics."""

import argparse
import os
from pathlib import Path
import time
from PIL import Image

from bench import PROBE, PROFILE, sample
from link import Control, lock, discover, choose, fields, check

FRAME = Path("/reference/.webcam/latest.jpg")


def fresh(after):
    # Reopen on every iteration because FFmpeg replaces the whole JPEG.
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        with FRAME.open("rb") as f:
            stamp = os.fstat(f.fileno()).st_mtime_ns
            age = time.time() - stamp / 1e9
            if stamp > after and 0 <= age < 2:
                with Image.open(f) as im:
                    check(im.size == (640, 480), "Recheck camera framing")
                    return stamp, im.convert("RGB")
        time.sleep(0.06)
    raise RuntimeError("No fresh camera frame")


def spot(im, base, channel, strip):
    # The strip crosses the bottom of the camera view. Use excess colour vs
    # the dark baseline to reduce sensitivity to auto-exposure and reflections.
    total = xsum = ysum = pixels = 0
    a, b = im.load(), base.load()
    c = "RGB".index(channel)
    for x in range(5, 310 if strip else 525, 2):
        center = 350 + 0.48 * x
        for y in range(
            max(0, int(center) - 35) if strip else 0,
            min(480, int(center) + 30) if strip else min(480, int(center) - 8),
            2,
        ):
            orig = b[x, y]
            curr = a[x, y]
            v = curr[c] - orig[c]
            score = v - max(
                curr[(c + 1) % 3] - orig[(c + 1) % 3],
                curr[(c + 2) % 3] - orig[(c + 2) % 3],
            )
            if score > 55:
                pixels += 1
                total += score * score
                xsum += x * score * score
                ysum += y * score * score
    return (pixels, round(xsum / total), round(ysum / total)) if total else (0, -1, -1)


def pad_centers():
    # Interpolate from the four corners observed in this fixed camera setup.
    # Sample pad centres. Exclude the bright reflections on the desk.
    for i in range(40):
        u, v = (i // 8) / 4, (i % 8) / 7
        x = (1 - v) * (225 - 144 * u) + v * (432 - 163 * u)
        y = (1 - v) * (425 - 67 * u) + v * (124 - 91 * u)
        yield round(x), round(y)


def pad_levels(im, base):
    # The illuminated face often clips white, while the nearby reflections
    # stay red. Compare the same physical cell across the whole sweep.
    now, ref = im.load(), base.load()
    for cx, cy in pad_centers():
        total = 0
        for x in range(cx - 11, cx + 12):
            for y in range(cy - 11, cy + 12):
                r, g, _ = now[x, y]
                r0, g0, _ = ref[x, y]
                total += 2 * (r - r0) + (g - g0)
        yield round(total / (3 * 23 * 23), 2)


def compare_positions(levels):
    # Compare each physical spot against its OWN measurements with the
    # other 39 lights on. Never force a one-to-one assignment.
    confirmed = 0
    for i in range(40):
        on = min(frame[i] for frame in levels[i])
        off, other = max(
            (frame[i], k) for k, pair in levels.items() if i != k for frame in pair
        )
        certain = on > max(0, off) + 2
        confirmed += certain
        print(
            "region",
            i,
            "min_on",
            on,
            "max_other",
            off,
            "other_pad",
            other,
            "distinct" if certain else "inconclusive",
        )
    print("Distinct positions", confirmed, "of 40")


def observe(c, slot, ops, locate=False):
    reset = "clear" if slot == 2 else "padOff"
    levels = {}

    def run(op):
        row = sample(c.device, c, slot, op)
        check(row["output"] == op, "Missing acknowledgement")
        print(time.strftime("%T", time.gmtime()), op, "ack", row["uid"], flush=True)
        return time.time_ns()

    run(reset)
    time.sleep(1.6)
    t, _ = fresh(0)
    _, base = fresh(t)
    try:
        for op in ops:
            stamp = run(op)
            # Ignore the first second, including any pre-request capture in flight.
            time.sleep(1.15)
            for _ in range(2):
                stamp, im = fresh(max(stamp, time.time_ns() - 100000000))
                if locate:
                    measured = list(pad_levels(im, base))
                    levels.setdefault(int(op[4:]), []).append(measured)
                    print("frame", stamp, "levels", *measured, flush=True)
                    continue
                print(
                    "frame",
                    stamp,
                    "samples,x,y",
                    *spot(im, base, op[3], slot == 2),
                    flush=True,
                )
            time.sleep(0.3)
    finally:
        stamp = run(reset)
        time.sleep(1.3)
        for _ in range(2):
            stamp, im = fresh(max(stamp, time.time_ns() - 100000000))
            print(
                "clear",
                stamp,
                "RGB",
                [spot(im, base, color, slot == 2)[0] for color in "RGB"],
                flush=True,
            )
    if locate:
        compare_positions(levels)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("test", choices=["corners", "pads", "strip", "positions"])
    args = parser.parse_args()
    with lock(PROBE), Control(choose(discover(), PROBE), 2) as c:
        check(
            c.device.path == "3-1" and fields(c.ask("VERSION"))["build"] == PROFILE,
            "Wrong bench",
        )
        status = fields(c.ask("STATUS"))
        check(
            all(status[k] == "0" for k in ("slot", "active", "queued", "pending")),
            "SWD busy",
        )
        fresh(0)
        if args.test == "strip":
            observe(c, 2, [f"led{color}{i:02}" for color in "RGB" for i in range(22)])
        elif args.test == "positions":
            observe(c, 3, [f"padR{i:02}" for i in range(40)], locate=True)
        else:
            ids = [0, 7, 32, 39] if args.test == "corners" else range(40)
            observe(c, 3, [f"pad{'RGB'[i%3]}{i:02}" for i in ids])


if __name__ == "__main__":
    main()
