"""Measure four fixed regions. Process only snapshots already logged by session.py."""

from pathlib import Path
import subprocess
import sys

# Centres in the installed 640 x 480 view, established from the corner walk.
centres = [(80, 420), (130, 350), (250, 210), (340, 120)]


def levels(frame):
    data = subprocess.check_output(
        [
            "ffmpeg",
            "-loglevel",
            "error",
            "-i",
            str(frame),
            "-pix_fmt",
            "rgb24",
            "-f",
            "rawvideo",
            "-",
        ]
    )
    assert len(data) == 640 * 480 * 3
    return [
        sum(
            2 * data[i] + data[i + 1]
            for y in range(b - 10, b + 10)
            for i in range(1920 * y + 3 * (a - 10), 1920 * y + 3 * (a + 10), 3)
        )
        / 1200
        for a, b in centres
    ]


def check(folder):
    assert __debug__
    blank = levels(folder / "blank-1.jpg")
    for key, expected in [
        ("blank", None),
        ("zero", 0),
        ("two", 1),
        ("five", 2),
        ("seven", 3),
        ("repeat", 0),
        ("clear", None),
    ]:
        for j in (1, 2):
            values = levels(folder / f"{key}-{j}.jpg")
            difference = [round(x - y, 1) for x, y in zip(values, blank)]
            print(key, j, *difference)
            if expected is None:
                assert max(map(abs, difference)) < 6
            else:
                value = difference.pop(expected)
                assert value > 20 and value > max(difference) + 10


if __name__ == "__main__":
    check(Path(sys.argv[1]))
