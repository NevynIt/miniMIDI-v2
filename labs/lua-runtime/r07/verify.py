import csv, subprocess
from pathlib import Path
from collections import Counter

b = Path("build-r07")


def rows(name):
    return list(csv.reader((b / name).read_text().splitlines()))


events = rows("events.csv")
boundary = (256 * 720000 + 108) // 109
assert [int(r[1]) for r in events] == list(range(len(events)))
assert [int(r[2]) for r in events] == sorted(int(r[2]) for r in events)
expected = Counter()
out = subprocess.check_output([b / "lua-5.4.8/src/lua", "r07/oracle.lua"], text=True)
for line in out.splitlines():
    step, kind, a, v = line.split()
    expected[((int(step) * 720000 + 108) // 109, kind, a, v)] += 1
actual = Counter(
    (int(r[2]), *r[4:7]) for r in events if int(r[2]) < boundary and r[4] != "orbit"
)
assert actual == expected, (
    list((expected - actual).items())[:4],
    list((actual - expected).items())[:4],
)
assert all(r[9] == "0" for r in events if int(r[2]) < boundary)
assert any(
    int(r[2]) == boundary and r[4:7] == ["on", "50", "74"] and r[9] == "1"
    for r in events
)
print(
    sum(actual.values()), "original commands matched, two passes, edited at", boundary
)
reference = list(csv.DictReader((b / "results/trace.csv").open()))
for name in ["straight", "jump"]:
    out = rows(name + ".csv")
    for row, ref in zip(out, [r for r in reference if r["run"] == name], strict=True):
        assert row[:4] + row[10:13] == [
            ref[k]
            for k in ("run", "order", "frame", "tick", "colour", "feedback", "pan")
        ], (row, ref)
        if ref["track"] == "0":
            assert row[4:7] == [ref[k] for k in ("kind", "a", "b")]
    print(name, len(out), "rows matched")
notes = rows("notes.csv")
assert len(notes) == 194
for i in range(0, 192, 6):
    attack, release = notes[i : i + 3], notes[i + 3 : i + 6]
    assert [r[2] for r in attack] == [r[2] for r in release]
    assert all(r[1] == "145" for r in attack) and all(r[1] == "129" for r in release)
    root = int(attack[0][2])
    assert [int(r[2]) - root for r in attack] == [
        0,
        3 if i // 12 % 8 in (0, 1, 6, 7) else 4,
        7,
    ]
assert notes[-2] == [str(boundary), "145", "50", "74", "1", "11", "26", "24"]
assert notes[-1][1:5] == ["129", "50", "0", "1"]
print("32 balanced triads, followed by one balanced direct note")
header = "run,order,frame,tick,kind,a,b,instrument,effect,side,colour,feedback,pan,track,status\n"
trace = header + "".join(
    (b / name).read_text() for name in ("events.csv", "straight.csv", "jump.csv")
)
(b / "expected.csv").write_text(trace)
