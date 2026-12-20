"""Compare observed deliveries with both handoffs. Never seed the rack with expected states."""
import csv
import json
import sys
from pathlib import Path

if not __debug__:
    raise SystemExit("Re-run with Python assertions enabled")
spec = json.loads(Path(__file__).with_name("bindings.json").read_text())
build = Path(sys.argv[1])
score = build / "score/r04/fixtures"
sweep = build / "dsp/r05"
fields = {
    "event": "width run order frame offset tick reached kind id target value track port status a b source to guestA guestB colour feedback pan".split(),
    "window": "width run patchTick frame tick action revision instrument effect midiA midiB audioA audioB dry fx0 fx2 busA busB wet bass messagesA messagesB loop events drops muted guestA guestB".split(),
}


def read(path):
    with path.open(newline="") as src:
        return list(csv.DictReader(src))


def expect(row, **values):
    for k, v in values.items():
        assert row[k] == str(v), (row["run"], row["frame"], k, row[k], v)


def position(frame, path):
    if path == "jump" and frame >= 96000:
        return 92160000 + (frame - 96000) * 120
    if frame >= 288000:
        return 34560000 + (frame - 288000) * 100
    return frame * 120


def compare(run, width):
    baseline = "jump" if run == "jump" else "straight"
    rows = [r for r in reference if r["run"] == baseline]
    moves = {r["order"]: r for r in writes if r["run"] == baseline and r["board"] == spec["controls"]["board"]}
    events = [r for r in actual["event"] if r["run"] == run and int(r["width"]) == width]
    windows = {int(r["frame"]): r for r in actual["window"] if r["run"] == run and int(r["width"]) == width}
    assert len(rows) == len(events) == (15 if run == "jump" else 49)
    held = {"A": set(), "B": set()}
    lanes = dict(colour=2400, feedback=4200, pan=0)
    for i, (row, ref) in enumerate(zip(events, rows)):
        f = int(ref["frame"])
        expect(row, **{k: ref[k] for k in "order frame tick kind id target value track port status a b source".split()})
        expect(row, offset=f % width, reached=position(f, run))
        assert i == int(row["order"]) and int(ref["offset48"]) == f % 48
        if row["order"] in moves:
            move = moves.pop(row["order"])
            expect(move, frame=f, raw=row["value"] or row["b"])
            lanes = {k: move[k] for k in lanes}
        expect(row, **lanes)
        # Expected differences in the two local experiments.
        to = ref["to"]
        if run == "pending" and 288000 <= f < 302400 and to == "slot1+guestB":
            to = "slot1"
        if run == "recovery" and 345600 < f <= 360000:
            held["A"].clear()
            held["B"].clear()
            to = ""
        expect(row, to=to)
        for side, keys in held.items():
            if to.endswith("guest" + side):
                if ref["kind"] == "on":
                    keys.add(int(ref["a"]))
                if ref["kind"] == "off":
                    keys.discard(int(ref["a"]))
            value = "+".join(map(str, sorted(keys)))
            assert row["guest" + side] == value
            if run in ("straight", "jump"):
                assert value == ref["guest" + side]
        w = windows[f - f % width]
        if ref["kind"] == "routes":
            expect(w, instrument=ref["instrument"], effect=ref["effect"], action="group" + ref["bus"])
    assert not moves
    actions = {0: "groupA"}
    if run == "jump":
        actions[96000] = "jump"
        expect(windows[96000], revision=1, instrument=10, effect=20, midiA="live",
               audioA="live", guestA="50+69", messagesA=1)
        expect(events[-1], guestA=50, pan=0)
    else:
        actions[288000] = "groupB"
        expect(windows[288000 - width], revision=1, fx0=1152, busA=1152, busB=0, guestA="57+60+64")
        expect(windows[288000], revision=2, fx0=2048, fx2=3399, busA=0, busB=2048,
               messagesA=0, messagesB=0 if run == "pending" else 3, bass=900)
        expect(windows[316800], messagesA=0, messagesB=4, guestA="57+60+64", guestB=69, bass=900)
        expect(windows[345600], bass=0, guestA="57+60+64")
        # Previous bus A was feeding a unity sum with the attenuated Return.
        for n in range(12):
            expect(windows[288000 + n * width], wet=1151 >> n)
    if run == "pending":
        actions[302400] = "online"
        expect(windows[288000], midiB="pending", audioB="live")
        expect(windows[302400], revision=3, midiB="live", guestB="", messagesB=0)
    if run == "recovery":
        actions.update({345600 - 6 * width: "feedback", 345600 + width: "panic",
                        345600 + 2 * width: "repair", 360000 + width: "resume"})
        for j in range(7):
            expect(windows[345600 + (j-6)*width], loop="delayed", events=min(32, 2 << j),
                   drops=max(0, j-4)*32, muted=0, revision=3)
        expect(windows[345600], wet=885, guestB=64)
        expect(windows[345600 + width], muted=1, loop="delayed", revision=3)
        expect(windows[345600 + 2 * width], muted=1, loop="off", revision=4)
        expect(windows[360000], muted=1, messagesB=0)
        expect(windows[360000 + width], muted=0, messagesB=0, guestA="", guestB="", busB=0)
        expect(windows[374400], muted=0, messagesB=1, guestB=67, busB=512)
        for f, w in windows.items():
            if f > 345600:
                expect(w, events=0, drops=64, wet=0, guestA="")
    if width == spec["windowFrames"]:
        if run == "straight":
            edit = spec[run]
            expect(windows[edit["frame"]], **{k: edit[k] for k in (
                "tick", "patchTick", "revision", "instrument", "effect", "messagesB", "guestA", "guestB")})
            expect(events[20], kind="routes", target=edit["group"], value=edit["value"])
            assert bindings["routes"][str(edit["group"])][str(edit["value"])]["cables"] == edit["cables"]
        if run == "pending":
            expect(windows[spec[run]["onlineFrame"]], action="online")
        if run == "jump":
            expect(windows[spec[run]["atFrame"]], action="jump", tick=spec[run]["seekTick"])
        if run == "recovery":
            for key, frame in spec[run].items():
                expect(windows[frame], action=key.removesuffix("Frame"))
    assert {f: r["action"] for f, r in windows.items() if r["action"]} == actions
    for f, w in windows.items():
        expect(w, patchTick=f // width, tick=position(f, run))
    return events


bindings = json.loads((score / "bindings.json").read_text())
assert bindings["revision"] == spec["score"]["revision"] == "glasshouse-1"
assert bindings["hz"] == spec["hz"] == 48000 and spec["windowFrames"] == 48
assert bindings["ticksPerQuarter"] == spec["ticksPerQuarter"] == 2880000
for i, side in enumerate("AB"):
    assert bindings["routes"]["1"][str(i)]["cables"] == [f"track0 → guest {side}", f"fx1 → bus {side}"]
assert json.loads((sweep / "bindings.json").read_text())["revision"] == spec["controls"]["revision"] == "sweep-1"
reference = read(score / "trace.csv")
writes = read(sweep / "results/trace.csv")
actual = {"event": [], "window": []}
with (build / "native.csv").open(newline="") as log:
    for kind, *values in csv.reader(log):
        actual[kind].append(dict(zip(fields[kind], values, strict=True)))
for run in ("straight", "jump", "pending", "recovery"):
    small, large = (compare(run, n) for n in (48, 64))
    for a, b in zip(small, large, strict=True):
        expect(a, **{k: v for k, v in b.items() if k not in ("width", "offset")})
    print(f"{run}: {len(small)} rows, deliveries and timing match at both widths")
for kind, filename in (("event", "trace"), ("window", "windows")):
    with (build / spec[filename]).open("w", newline="") as out:
        writer = csv.DictWriter(out, fields[kind], lineterminator="\n")
        writer.writeheader()
        for row in actual[kind]:
            if kind == "window" or row["width"] == "48":
                writer.writerow(row)
