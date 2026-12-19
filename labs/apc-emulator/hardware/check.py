"""Verify the stored R20 comparisons. No probe, webcam or capture dependencies."""

import json
from itertools import combinations
from math import dist
from statistics import median

from report import CORNERS, PAGE_CHANGES, FRAMES, HERE, RESULTS, check


def load(path):
    return [json.loads(line) for line in path.read_text().splitlines()]


def read_pass(name):
    trace = json.loads((HERE.parent / f"fixtures/{name}.json").read_text())
    assert trace["portId"] == 1 and trace["model"] == "APC Key 25 mk2"
    rows = load(HERE / f"{name}.jsonl")
    last, packets = 0, 55
    samples = {}
    for row, frame in zip(rows, trace["frames"], strict=True):
        assert row["name"] == frame["name"] and row["name"] not in samples
        assert last < row["ack"]
        packets += sum((len(msg) + 2) // 3 for msg in frame["messages"])
        assert row["status"] == (
            f"R20 C 5044187858B16B0C 09e8:004e tx={packets} fail=0 rx=0 over=0 err=0 in=0"
        )
        for point, delay in zip(row["samples"], (2100, 2850), strict=True):
            assert 0 <= point["age"] < 4000
            assert point["time"] - row["ack"] >= delay - 1
            assert point["time"] > last
            last = point["time"]
        samples[row["name"]] = row["samples"]
    print(name, len(rows), "paired observations,", packets, "packets including clear")
    return samples


def positions():
    walk = read_pass("walk")
    # Two stable hot spots in a single-lamp frame. The camera looks obliquely
    # down the keys, so a row slopes up and right, a column up and left.
    for sample in range(2):
        grid = []
        for n in [*range(40), *range(64, 72), *range(83, 87)]:
            pair = [s["spot"] for s in walk[f"single-{n}"]]
            assert min(p[2] for p in pair) >= 150
            assert dist(pair[0][:2], pair[1][:2]) <= 5
            x, y = pair[sample][:2]
            if n < 40:
                if n % 8:
                    assert x > grid[n - 1][0] and y < grid[n - 1][1]
                if n >= 8:
                    assert x < grid[n - 8][0] and y < grid[n - 8][1]
            grid.append((x, y))
        assert min(dist(a, b) for a, b in combinations(grid, 2)) > 15
    print("Both samples agree on 40 positions, 8 track lamps and scenes 2–5.")
    print("Scene 1, Play and Record lamp positions inconclusive.")


def clearing():
    samples = read_pass("clear")
    for name in ("red-7", "off-1", "red-7b", "off-7", "red-1", "off-1b"):
        assert all(min(s["red"]) > 70 for s in samples[name])
    for name in ("dark", "zero-1", "zero-7", "rgb-only", "rgb-only-repeat", "end"):
        assert all(s["max"] < 25 for s in samples[name])
    for a, b in zip(samples["green"], samples["rgb-from-green"], strict=True):
        assert min(a["red"]) > 70
        assert all(
            max(abs(u - v) for u, v in zip(x, y)) < 12
            for x, y in zip(a["rgb"], b["rgb"])
        )
    print("Observed divergence on pads 17–19. Note Off left the lights on.")
    print("Zero colour cleared. Custom RGB showed no clear change on this connection.")


def layouts():
    data = check(load(RESULTS))
    for name, pad in CORNERS.items():
        assert all(s.index(max(s)) == pad for s in data[name]["delta"])
    for n in (4, 18, 30):
        readings = [median(s[n] for s in data[f"green-{i}"]["delta"]) for i in range(7)]
        assert readings == sorted(readings) and readings[-1] > readings[0]
    assert {f.get("page") for f in FRAMES} == {
        None,
        "Patchbay",
        "Steps",
        "Lanes",
        "Patterns",
        "Mixer",
        "Sends",
    }
    # Compare red-channel change in selected regions of interest, away
    # from saturated channels. These are counts relative to the baseline.
    for a, b, where, n, sign in PAGE_CHANGES:
        for x, y in zip(data[a][where], data[b][where], strict=True):
            assert sign * (y[n][0] - x[n][0]) >= 10, (a, b, n)
    for n in range(40):
        level = [
            median(s[n] for s in data[key]["delta"])
            for key in ("Sends-echo", "Sends-repeat")
        ]
        assert abs(level[0] - level[1]) <= 2
    print(
        "Four corners, green intensity order, six page layouts and repeated Sends agree."
    )


if __name__ == "__main__":
    layouts()
    positions()
    clearing()
