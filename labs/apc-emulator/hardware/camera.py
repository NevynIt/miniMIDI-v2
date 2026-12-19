"""Read fresh frames in memory. Persist pad measurements only, never pixels."""

import os
from pathlib import Path
import time

import numpy as np
from PIL import Image

FRAME = Path("/reference/.webcam/latest.jpg")


# Fixed bench, Dec 19. Median of hot pixels within each projected pad
# when its group alone was green. Recheck with the independent positions walk.
PADS = [
    (130, 412),
    (150, 375),
    (180, 335),
    (213, 295),
    (248, 253),
    (286, 213),
    (322, 167),
    (363, 119),
    (104, 393),
    (114, 362),
    (145, 314),
    (177, 273),
    (210, 232),
    (245, 188),
    (286, 142),
    (320, 95),
    (58, 385),
    (84, 347),
    (110, 293),
    (140, 251),
    (173, 207),
    (207, 164),
    (242, 116),
    (287, 73),
    (25, 366),
    (58, 323),
    (79, 273),
    (108, 229),
    (138, 185),
    (169, 138),
    (202, 87),
    (235, 40),
    (13, 350),
    (37, 311),
    (49, 264),
    (80, 209),
    (105, 161),
    (135, 113),
    (164, 61),
    (190, 21),
]


def fresh(after):
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline:
        with FRAME.open("rb") as f:
            stamp = os.fstat(f.fileno()).st_mtime
            age = time.time() - stamp
            if stamp > after and 0 <= age < 4:
                with Image.open(f) as im:
                    if im.size != (640, 480):
                        raise RuntimeError("Framing changed")
                    return (
                        stamp,
                        round(age * 1000),
                        np.asarray(im.convert("RGB"), dtype=float),
                    )
        time.sleep(0.04)
    raise RuntimeError("Stale camera")


def pair(ack):
    a = fresh(ack + 2.10)
    b = fresh(max(a[0] + 0.25, ack + 2.85))
    return a, b


def measure(image, baseline):
    # Keep a small core in each lamp even near the clipped top-left corner.
    # Compare colour away from clipped centres for the isolated corners.
    diff = image - baseline
    cores, rims = [], []
    for x, y in PADS:
        core = diff[y - 5 : y + 6, x - 5 : x + 6]
        cores.append(core.mean(axis=(0, 1)))
        left = max(0, x - 23)
        top = max(0, y - 23)
        area = diff[top : y + 24, left : x + 24]
        dy, dx = np.ogrid[top - y : 24, left - x : 24]
        r = dx * dx + dy * dy
        rims.append(area[(r >= 12**2) & (r <= 23**2)].mean(axis=0))
    return dict(
        core=np.rint(cores).astype(int).tolist(), rim=np.rint(rims).astype(int).tolist()
    )


def peaks(image, baseline):
    # Find candidate button lights, without presupposing which ones are in view.
    diff = image - baseline
    means = diff.reshape(120, 4, 160, 4, 3).mean(axis=(1, 3))
    scores = means.max(axis=-1)
    points = []
    for _ in range(12):
        y, x = np.unravel_index(scores.argmax(), scores.shape)
        if scores[y, x] < 55:
            break
        points.append(
            [int(x) * 4 + 2, int(y) * 4 + 2, *means[y, x].round().astype(int).tolist()]
        )
        scores[max(0, y - 5) : y + 6, max(0, x - 5) : x + 6] = 0
    return points
