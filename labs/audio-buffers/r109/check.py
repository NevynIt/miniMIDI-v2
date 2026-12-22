"""Recompute the nine receive comparisons from the public panel counters."""
from pathlib import Path
import functools
import re
import subprocess

root = Path(__file__).resolve().parents[1]
here = root / "r109"
exe = root / "build/r109/reference"
boards = "ABC"
pins = {"A": 4, "B": 6, "C": 5}


@functools.lru_cache(None)
def reference(run, n):
    text = subprocess.check_output([exe, str(n), str(run)], text=True)
    return dict(zip(boards, re.search(r"ABC=([0-9a-f/]+)", text)[1].split("/"), strict=True))


def parse(text):
    record = {}
    for line in text.splitlines():
        # Keep only anonymous, numeric fixture records. No console logs or IDs.
        parts = line.split()
        name = parts[0]
        if name == "end":
            assert parts[1] == board
            continue
        if name in ("R120", "lane"):
            key = parts.pop(1)
            assert key in boards
        values = {}
        for token in parts[1:]:
            field, value = token.split("=")
            if field == "blocks":
                values[field], values["total"] = map(int, value.split("/"))
            elif field == "digest":
                assert re.fullmatch("[0-9a-f]{8}", value)
                values[field] = value
            else:
                values[field] = int(value, 16 if field in ("oe", "flags") else 10)
        if name == "R120":
            board = key
            assert key not in record
            record[board] = values
            values["lanes"] = {}
        elif name == "lane":
            record[board]["lanes"][key] = values
        else:
            assert name in ("time", "load", "panel")
            record[board][name] = values
    assert list(record) == list(boards)
    return record


def check_run(n, take):
    bad = []
    for board, stats in take.items():
        assert stats["run"] == n and not stats["flags"] and not stats["rejects"]
        assert stats["blocks"] <= stats["total"]
        assert stats["state"] == ({"C": 3} if n == 112 else {"B": 3} if n == 113 else
                                  {"A": 3, "B": 4, "C": 4} if n == 114 else {}).get(board, 2)
        assert stats["blocks"] == (stats["total"] if stats["state"] == 2 else 700)
        if n >= 103:
            phase = {105: 3, 108: 3, 110: 2, 111: 5}.get(n, 4)
            assert stats["panel"] == {"phase": phase if board == "A" else 3, "oe": 0}
            t = stats["time"]
            assert not (t["missed"] or t["over750"] or stats["late"])
            assert t["age"] < 1000 and t["service"] <= 750 and t["copy"] < 50
            assert t["skew"] <= 8
        assert list(stats["lanes"]) == list(boards)
        ref = reference(n, stats["blocks"])
        for sender, lane in stats["lanes"].items():
            assert lane["gp"] == pins[sender]
            assert lane["good"] + lane["bad"] == stats["blocks"]
            if lane["bad"]:
                bad.append((sender + board, lane["bad"]))
                assert lane["first"] < stats["blocks"]
                if n in (112, 113):
                    assert lane["first"] == lane["good"] == 700
                if n in (101, 102, 108, 111):
                    assert lane["first"] == lane["seen"] and lane["reason"] == 2
            else:
                assert lane["first"] == 0xffffffff and lane["digest"] == ref[sender]
    expected = {
        100: [("BA", 2), ("CA", 5), ("BB", 2), ("CB", 3), ("BC", 2), ("CC", 3)],
        101: [("CA", 2)], 102: [("CA", 7)], 108: [("CA", 2)],
        110: [("CA", 2000)], 111: [("CA", 139)],
        112: [("CA", 2300), ("CB", 2300)], 113: [("BA", 2300), ("BC", 2300)],
    }
    assert bad == expected.get(n, []), (n, bad)
    q = take["A"]["load"]
    assert q["ok"] == q["calls"] and not q["failures"]
    assert (q["ok"] > 0) == (n not in (100, 101, 107, 108))
    if n == 116:
        assert q["ok"] == 3749
        assert all(s["blocks"] == 120000 for s in take.values())
    if n == 117:
        assert q["ok"] == 499
    print(n, take["A"]["blocks"], "service us", *(s["time"]["service"] for s in take.values()),
          "Halo", q["ok"], "bad sender→receiver", bad)


if __name__ == "__main__":
    exe.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run(["g++", "-O3", "-std=c++17", str(root / "r120/stations.cpp"), "-o", exe], check=True)
    sweep = {t: [0, 0] for t in range(2, 6)}
    for n in range(100, 118):
        take = parse((here / f"results/{n}.txt").read_text())
        check_run(n, take)
        if n >= 103 and n not in (112, 113, 114):
            a = take["A"]
            counts = sweep[a["panel"]["phase"]]
            counts[0] += a["lanes"]["C"]["bad"]
            counts[1] += a["blocks"]
    assert sweep == {2: [2000, 2000], 3: [2, 32000], 4: [0, 206000], 5: [139, 2000]}
    print("GP5 at A, ticks after high and [bad, total]", sweep)
