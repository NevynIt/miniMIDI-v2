"""Recompute the evidence from saved numbers only, with no board or camera."""

import gzip
import json
import math
import re
import statistics
import sys
from pathlib import Path
from cases import OUT, ROOT, generate, parse, verify, PAGES

BASE = Path(__file__).parent / "results"
WEB = ROOT / "web/r85"


def metrics(times):
    return dict(
        n=len(times),
        median=statistics.median(times),
        p95=sorted(times)[math.ceil(0.95 * len(times)) - 1],
        maximum=max(times),
    )


def record():
    # Only numerical summaries, scripted responses and supervised handback.
    # No raw controller input or camera frames.
    BASE.mkdir(exist_ok=True)
    for src in [
        "power.log",
        "pilot.txt",
        "pilot2.txt",
        "pilot3.txt",
        "first/run.txt",
        "run.txt",
    ]:
        data = (OUT / src).read_text().replace(str(ROOT), ".")
        (BASE / (src.replace("/", "-").replace(".log", ".txt"))).write_text(data)
    for prefix in ["first/", ""]:
        raw = (OUT / prefix / "measured.jsonl").read_bytes()
        (BASE / (prefix.replace("/", "-") + "board.jsonl.gz")).write_bytes(
            gzip.compress(raw, mtime=0)
        )
        data = (OUT / prefix / "optical.jsonl").read_text()
        (BASE / (prefix.replace("/", "-") + "optical.jsonl")).write_text(data)


def board(prefix, cases):
    lines = (BASE / (prefix + "run.txt")).read_text()
    assert "Lock released. R85 silent." in lines
    assert lines.count("49152 flash bytes matched, audio idle, heartbeat") == 2
    assert lines.count("GP2-22 released, PIO1 idle") == 2
    assert lines.count("oe=00000000 pulls=00000000 pio0=0 pio1=0") >= 2
    assert "final clear OK" in lines and "independent live MIDI IN count 0" in lines
    assert "fail=0 rx=0 over=0 err=0 in=1" in lines.split("final counters")[-1]
    measured = [
        json.loads(line)
        for line in gzip.decompress(
            (BASE / (prefix + "board.jsonl.gz")).read_bytes()
        ).splitlines()
    ]
    steps = [e for c in cases for e in c["events"]]
    assert len(steps) == len(measured)
    all_us, changed, midi, acks = [], [], [], []
    writes = 0
    photos = {}
    for step, (ack, us, reply) in zip(steps, measured, strict=True):
        assert reply == step["expected"]
        acks.append(ack)
        all_us.append(us)
        _, delta = parse(reply)
        if delta:
            writes += len(delta) // 6
            changed.append(us)
            if step["cmd"].startswith("M "):
                midi.append(us)
        if "photo" in step:
            photos[step["photo"]] = ack
    assert acks == sorted(acks)
    assert f"USB {writes} MIDI writes {len(steps)} commands" in lines
    counters = list(map(int, re.findall(r"'tx': '(\d+)'", lines)))
    assert counters[1] - counters[0] == writes
    return (
        dict(
            writes=writes,
            gaps=0,
            steps=len(steps),
            allUs=metrics(all_us),
            changedUs=metrics(changed),
            midiChangedUs=metrics(midi),
        ),
        photos,
    )


def optics(photos):
    rows = [
        json.loads(line) for line in (BASE / "optical.jsonl").read_text().splitlines()
    ]
    assert len(rows) == len(set(e["name"] for e in rows)) == 61
    pairs = {r["name"]: r["frames"] for r in rows}
    previous = 0
    ages = []
    for r in rows:
        a, b = r["frames"]
        assert previous <= r["ack"] and r["ack"] + 2100 <= a["stamp"] < b["stamp"]
        assert b["stamp"] >= a["stamp"] + 249
        previous = b["stamp"]
        ages.extend([a["age"], b["age"]])
        if r["name"] in photos:
            assert r["ack"] == photos[r["name"]]
    assert 0 <= min(ages) <= max(ages) < 4000
    for name in ["dark", "blank", "end"]:
        assert max(f["peak"] for f in pairs[name]) < 25
    for name in [
        *PAGES,
        "picker-A",
        "picker-B",
        "alphabet",
        "save",
        "saved",
        "collision",
    ]:
        assert name in photos and min(f["peak"] for f in pairs[name]) >= 80
    centres = {}
    for n in list(range(40)) + [64, 65]:
        a, b = [f["spot"] for f in pairs[f"lamp-{n}"]]
        if min(a[2], b[2]) < 100 or min(a[3], b[3]) < 80 or math.dist(a[:2], b[:2]) > 5:
            continue
        centres[n] = b[:2]
    # Do not publish a second position if the isolated spots coincide.
    assert (
        min(
            math.dist(a, b)
            for i, a in centres.items()
            for j, b in centres.items()
            if i != j
        )
        > 10
    )
    assert 64 in centres and 65 in centres
    visible = [n for n in centres if n < 40]
    partial = [n for n in visible if centres[n][0] < 8]
    unknown = sorted(set(range(40)) - set(visible))
    # 64 and 65 were calibrated last. Computer-only labels never affect them.
    lamps = {
        n: [r["levels"][-2:] for r in pairs[n]] for n in ["save", "saved", "collision"]
    }
    for a, b in lamps["save"]:
        assert a > b + 80
    for a, b in lamps["collision"]:
        assert b > a + 80
    for a, b in lamps["saved"]:
        assert max(a, b) < 35
    return dict(
        visible=sorted(visible),
        partial=sorted(partial),
        inconclusive=unknown,
        observations=f"Green marks {len(visible)} detected positions. The edge clips pads "
        + ", ".join(map(str, sorted(partial)))
        + ". Amber marks inconclusive positions. Two fresh frames per state.",
        frameCount=len(ages),
        maxFrameAgeMs=max(ages),
        trackDelta=lamps,
        finalClearPeak=[f["peak"] for f in pairs["end"]],
    )


def export():
    cases = verify(generate())
    run, photos = board("", cases)
    first, _ = board("first-", cases)
    assert [first[k] for k in ("steps", "writes")] == [
        run[k] for k in ("steps", "writes")
    ]
    initial = [
        json.loads(line)
        for line in (BASE / "first-optical.jsonl").read_text().splitlines()
    ]
    duplicates = sum(
        r["frames"][0]["stamp"] == r["frames"][1]["stamp"] for r in initial
    )
    assert duplicates == 16
    result = dict(run, **optics(photos))
    replay = dict(
        source="R85 deterministic replay, no human input. Times in ms relative to case start.",
        paths=["Shift + Sustain", "Shift + Select", "Shift + Track 8"],
        pages=PAGES,
        format="setup = path, page, enable 40 destinations. Input = [ms, port, status, note or CC, value] or [ms] for timer. Checkpoints after N inputs. Each case starts with a new R66 RAM catalog.",
        modes=["closed", "browse", "edit", "save", "replace", "boot"],
        cases=[],
    )
    total = 0
    held = {}
    for c in cases:
        reset, *events = c["events"]
        setup = list(map(int, reset["cmd"].split()[1:]))
        inputs = [list(map(int, e["cmd"].split()[1:])) for e in events]
        checks = [
            dict(after=i, **e["check"])
            for i, e in enumerate(c["events"])
            if "check" in e
        ]
        replay["cases"].append(
            dict(id=c["id"], setup=setup, inputs=inputs, checks=checks)
        )
        total += sum(len(e) == 5 for e in inputs)
        if c["id"].startswith("from-"):
            p = "ABF"[setup[0]]
            end, _ = parse(events[-1]["expected"])
            held.setdefault(p, []).append((end["blocked"], end["pedals"], end["lifts"]))
    assert held == dict(A=[(1, 2, 2)] * 20, B=[(0, 1, 1)] * 20, F=[(0, 1, 1)] * 20)
    result.update(
        cases=len(cases),
        injectedMidi=total,
        physicalMidiIn=0,
        unintendedLaunches=0,
        positiveControlLaunches=2,
        missedReleases=0,
        timing="Board microseconds from UART command dispatch to final USB completion. The serialized fixture controls event order and time. No physical input latency measurement.",
        outcome="No missed releases or unintended launches in replay. In all 20 held-pedal trials, Shift + Select kept Sustain down. Shift + Sustain needed a pedal lift. Track 1 lit for a new name and Track 2 for replacement. The pads alone could not show the spelling.",
        firstPass=dict(duplicateFramePairs=duplicates, **first),
    )
    for name, data in [("summary", result), ("replay", replay)]:
        path = WEB / (name + ".json")
        text = (
            json.dumps(
                data,
                ensure_ascii=False,
                indent=2 if name == "summary" else None,
                separators=(",", ":"),
            )
            + "\n"
        )
        if "--write" in sys.argv:
            path.write_text(text)
        else:
            assert path.read_text() == text
    print(json.dumps(result, ensure_ascii=False))


if __name__ == "__main__":
    if "--capture" in sys.argv:
        record()
    export()
