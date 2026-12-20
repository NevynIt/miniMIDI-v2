"""Check the real player against R04, then independently verify the local and remote deliveries."""

import csv
import json
import sys
from collections import defaultdict
from pathlib import Path

project, log, dest = map(Path, sys.argv[1:])
cfg = json.loads(Path(__file__).with_name("bindings.json").read_text())
source = list(
    csv.DictReader((project / "r04/fixtures/trace.csv").read_text().splitlines())
)
records = defaultdict(list)
for tag, *row in csv.reader(log.read_text().splitlines()):
    records[tag].append(row)

kinds = ["tempo", "instrument", "effect", "routes", "parameter"]


def callback(r):
    row = [r[k] for k in ("order", "frame", "tick")]
    if r["kind"] in kinds:
        return row + [
            "cue",
            r["id"],
            str(kinds.index(r["kind"])),
            r["target"],
            r["value"],
        ]
    if r["kind"] == "jump":
        return row + ["jump"]
    return (
        row
        + ["midi"]
        + [r[k] for k in ("id", "track", "port", "status", "a", "b", "source")]
    )


for run in ["straight", "jump", "24", "47", "48", "49", "64"]:
    expected = [
        callback(r)
        for r in source
        if r["run"] == ("jump" if run == "jump" else "straight")
    ]
    got = [row for name, *row in records["score"] if name == run]
    assert len(got) == len(expected), (run, len(got), len(expected))
    for a, b in zip(expected, got):
        assert a == b, (run, "R04 discrepancy", a, b)
for r in source:
    assert int(r["frame"]) % 48 == int(r["offset48"])


def scale(x, src, dst):
    lo, hi = src
    num = (x - lo) * dst[1] + (hi - x) * dst[0]
    return (1 if num >= 0 else -1) * ((abs(num) + (hi - lo) // 2) // (hi - lo))


def oracle(run):
    rows = []
    for row in source:
        if row["run"] != run:
            continue
        if row["kind"] == "parameter":
            name = {"1": "Sweep", "2": "Colour"}[row["target"]]
            value = row["value"]
        elif row["kind"] == "cc" and row["track"] == "0" and row["a"] == "74":
            name, value = "CC74", row["b"]
        else:
            continue
        rows.append((int(row["frame"]), int(row["order"]), name, int(value)))
    return rows


straight = oracle("straight")
assert [(f, x) for f, _, name, x in straight if f and name == "Sweep"] == [
    (288000 + i * 14400, -8000 + i * 2000) for i in range(9)
]
take = [(f, i + (f > 308417), name, x) for f, i, name, x in straight] + [
    (308417, 28, "Knob", 112)
]
for run, inputs in [
    ("straight", straight),
    ("jump", oracle("jump")),
    ("takeover", sorted(take)),
]:
    for board in ["A", "B"]:
        rows = [r[2:] for r in records["trace"] if r[:2] == [run, board]]
        assert len(rows) == len(inputs)
        for actual, (frame, order, name, raw) in zip(rows, inputs):
            at = frame + (cfg["peer"]["leadFrames"] if board == "B" else 0)
            sent, arrived, due, rank, o48, o64, src, value, *outputs = actual
            assert frame <= int(arrived) <= at and src == name
            assert list(map(int, (sent, due, rank, o48, o64, value))) == [
                frame,
                at,
                order,
                at % 48,
                at % 64,
                raw,
            ]
            if name in ["Sweep", "Knob"]:
                x = raw if name == "Sweep" else scale(raw, (0, 127), cfg["domain"])
                state = [
                    scale(x, cfg["domain"], v["sweep"]) for v in cfg["outputs"].values()
                ]
            else:
                domain = cfg["domain"] if name == "Colour" else (0, 127)
                state[0] = scale(raw, domain, cfg["outputs"]["Glass.colour"]["direct"])
            assert state == list(map(int, outputs)), (run, board, actual, state)

zoom = {
    (int(width), int(frame)): tuple(map(int, values))
    for width, frame, *values in records["zoom"]
}
for width in (48, 64):
    start = 288124 - 288124 % width
    for frame in range(287984, 288384):
        cell, step, linear = zoom[width, frame]
        assert step == (1058 if frame < 288000 else 3628 if frame < 288124 else 3240)
        assert cell == (3240 if frame >= start else step)
        # Counterfactual future events never enter either ramp.
        expected = 1058
        if 288000 <= frame < 288124:
            expected = scale(frame - 287999, (0, 240), (1058, 3628))
        if frame >= 288124:
            expected = scale(min(frame - 288123, 240), (0, 240), (2386, 3240))
        assert linear == expected
assert len(zoom) == 800

headers = {
    "trace": "run,board,sourceFrame,arrivalFrame,frame,order,offset48,offset64,input,raw,colour,feedback,pan",
    "windows": "run,board,width,frames,blocks,writes,peakQueued,cellWrongFrames,firstWrong,maxOffset,glideDifferentFrames",
    "probe": "run,frame,base,offset,cellC,cellF,cellP,stepC,stepF,stepP,linearC,linearF,linearP",
    "zoom": "width,frame,cell,step,linear",
    "lfo": "frame,pulseBeforeGlass,glassBeforePulse",
}
for tag, header in headers.items():
    with (dest / f"{tag}.csv").open("w") as file:
        writer = csv.writer(file, lineterminator="\n")
        writer.writerow(header.split(","))
        for row in records[tag]:
            assert len(row) == len(header.split(","))
            writer.writerow(row)
(dest / "digital.txt").write_text("".join(",".join(r) + "\n" for r in records["test"]))
print(
    "Glasshouse-1 exact · 49 straight callbacks × 6 clock splits + 15 jump rows · A and B verified"
)
