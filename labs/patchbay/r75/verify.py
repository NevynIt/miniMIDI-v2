"""Drive one native and one WASM engine. Goldens are read only by this comparator."""
import csv
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys

if not __debug__:
    raise SystemExit("Enable assertions for the comparator.")
build = Path("../build-r75")
results = build / "results"
results.mkdir(exist_ok=True)
spec = json.loads((build / "replay.json").read_text())
native = build / (sys.argv[1] if len(sys.argv) > 1 else "native")
actions = ["none", "move", "detach", "attach", "panic", "resume", "back", "reject", "boost", "clean"]
inputs = ["send", "arrive", "drop", "queue"]
paths = ["Offline", "USB", "TDM"]
reasons = "none attack release sustained pedal stale duplicate orphan muted full invalid changed dropped silenced resumed queued".split()
fields = "revision path gen_1 gen_2 gates down sustain panic attacks releases stale duplicates gain divisor rejected dropped count routed notes_1 notes_2".split()
names = "dry drive usb tdm mix".split()
events, windows, summary = [], [], []
slots = spec["slots"]
assert (slots, spec["hz"], spec["framesPerSlot"]) == (7500, 48000, 32)
dry = (build / "dry.pcm").read_bytes()
with (build / "r48-events.csv").open() as f:
    reference = list(csv.DictReader(f))


def write(name, rows):
    with (results / (name + ".csv")).open("w") as f:
        csvout = csv.DictWriter(f, fieldnames=rows[0].keys(), lineterminator="\n")
        csvout.writeheader()
        csvout.writerows(rows)


def expected_notes(value):
    return 0 if value == "-" else sum(1 << (int(k) - 60) for k in value.split())


def request(tape, bed):
    data = bytearray(slots * 364)
    for k in range(slots):
        struct.pack_into("<I", data, k * 364, k)
        struct.pack_into("<32i", data, k * 364 + 236, *struct.unpack_from("<32h", bed, k * 64))
    view = {}
    for e in tape:
        k, op = e["slot"], e["op"]
        if op in actions:
            struct.pack_into("<I", data, k * 364 + 4, actions.index(op))
        else:
            count = data[k*364 + 8] + 1
            assert count <= 8
            struct.pack_into("<I", data, k * 364 + 8, count)
            struct.pack_into("<7I", data, k * 364 + 12 + (count-1)*28, inputs.index(op),
                             e["pc"], paths.index(e["path"]), e["gen"], e["serial"],
                             int(e["midi"], 16), e.get("due", 0))
            if op == "queue":
                # A due row is an expected observation only. The C++ clock owns delivery.
                view[e["due"]] = [dict(e, slot=e["due"], op="arrive")]
        view.setdefault(k, []).append(e)
    return data, view


def check_case(case, tape):
    original = case if case in ("pair","stale","stuck","pedal","panic") else "pair"
    if case == "overtaken":
        original = "stuck"
    reference_audio = (build / (original + ".s16le")).read_bytes()
    bed = dry
    if case == "panic":
        # R48 has already scrubbed staged upstream music in this particular trace.
        bed = b"".join(reference_audio[i:i+2] for i in range(0,len(reference_audio),8))
    data, view = request(tape, bed)
    out = subprocess.run([native], input=data, stdout=subprocess.PIPE, check=True).stdout
    wasm = subprocess.run(["node", "wasm.cjs"], input=data, stdout=subprocess.PIPE, check=True).stdout
    assert len(out) == slots*784
    if out != wasm:
        byte = next(i for i, (a, b) in enumerate(zip(out, wasm, strict=True)) if a != b)
        raise AssertionError((case, "native/WASM byte", byte, "slot", byte//784))
    with (build / (original + ".csv")).open() as f:
        owners = [row for row in csv.DictReader(f) for _ in range(int(row["end_slot"])-int(row["start_slot"]))]
    golden_events = [e for e in reference if e["case"] == case]
    begin = len(events)
    pcm, mix = bytearray(), bytearray()
    last_revision = 0
    peak = peak_drive = different = 0
    for k in range(slots):
        words = struct.unpack_from("<196i",out,k*784)
        state = dict(zip(fields, words))
        ref = owners[k]
        compare_keys = ["gates","down","sustain","panic","attacks","releases"]
        if case == original:
            compare_keys += ["gen_1","gen_2","stale","duplicates"]
            assert paths[state["path"]] == ref["path_1"]
        for key in compare_keys:
            goal = int(ref[key])
            if case == "late" and 2210 <= k < 2223:
                goal = {"gates":3, "down":3, "releases":0}.get(key, goal)
            assert state[key] == goal, (case,k,key,state[key],goal)
        for key in ("notes_1","notes_2"):
            expected = expected_notes(ref[key])
            if case == "late" and key == "notes_1" and 2210 <= k < 2223:
                expected = 1
            assert state[key] == expected, (case,k,key)
        assert not state["dropped"]
        rows = view.get(k, [])
        edit = next((e["op"] for e in rows if e["op"] in actions), "none")
        last_revision += int(not k or edit in ("move","back","detach","attach","boost","clean"))
        assert state["revision"] == last_revision
        assert state["rejected"] == int(case == "roundtrip" and k >= 2200)
        n = 0
        for e in rows:
            op = e["op"]
            if op in inputs:
                verdict, gates = words[20+n*2:22+n*2]
                n += 1
                path, gen = e["path"], e["gen"]
                if op != "arrive":
                    assert (path, gen) == ((paths[state["path"]],state["gen_1"]) if e["pc"]==1 else ("TDM",state["gen_2"]))
                result = reasons[verdict]
            else:
                gates = state["gates"]
                path, gen = (paths[state["path"]], state["gen_1"]) if op not in ("panic","resume") else ("Offline",0)
                result = {"panic":"silenced","resume":"resumed","reject":"rejected"}.get(op, "changed")
            event = dict(case=case, slot=k, frame=32*k, action="input" if op in inputs else op,
                         pc=e.get("pc",int(bool(gen))), path=path, generation=gen, serial=e.get("serial",0),
                         midi=e.get("midi","-"), result=result, gates=gates)
            if golden_events:
                target = golden_events[len(events)-begin]
                assert all(str(event[key]) == val for key,val in target.items()), (target,event)
            events.append(dict(**event, operation=op, revision=state["revision"]))
        assert n == state["count"] and state["routed"] == (0 if state["panic"] else n)
        boosted = case != "fixed" and k >= 2197 and not (case=="roundtrip" and k>=2202)
        assert state["gain"] == state["divisor"] == 1+boosted
        selected = "tdm" if boosted else "usb"
        block = {name:words[36+j*32:68+j*32] for j,name in enumerate(names)}
        expected = struct.unpack_from("<128h", reference_audio, k*256)[3::4]
        if block["dry"] != expected:
            assert case=="late" and 2210 <= k <= 2223, (case,k,"PCM")
            different += sum(a != b for a,b in zip(block["dry"],expected))
        assert block["drive"] == tuple(v*state["gain"] for v in block["dry"])
        assert block[selected] == block["dry"] and not any(block["usb" if boosted else "tdm"])
        backing = struct.unpack_from("<32h",bed,k*64)
        assert block["mix"] == tuple(v+b for v,b in zip(block["dry"],backing)), (case,k,"mix")
        peak = max(peak,*map(abs,block["dry"]))
        peak_drive = max(peak_drive,*map(abs,block["drive"]))
        pcm.extend(struct.pack("<32h",*block["dry"]))
        mix.extend(struct.pack("<32h",*block["mix"]))
        if rows or k in (2159,2196,2197,2198,2241,7499):
            windows.append(dict(case=case,slot=k,frame=k*32,**state,
                                **{name+"_first":block[name][0] for name in names},
                                **{name+"_last":block[name][-1] for name in names}))
    if golden_events:
        assert len(events)-begin == len(golden_events)
    if case == "late":
        assert different and [(e["slot"],e["result"]) for e in events[begin:] if e["slot"] >= 2210] == [
            (2210,"queued"),(2223,"release"),(2227,"duplicate"),(2240,"release")]
    if case == "overtaken":
        assert [(e["slot"],e["result"]) for e in events[begin:] if 2240 <= e["slot"] <= 2253] == [
            (2240,"queued"),(2245,"pedal"),(2253,"duplicate")]
        assert state["gates"] == 2 and state["duplicates"] == 1
        assert not any(e["result"] == "dropped" for e in events[begin:])
    if case == "roundtrip":
        assert state["stale"] == 1 and state["gen_1"] == 3
    summary.append(dict(case=case,slots=slots,events=len(events)-begin,attacks=state["attacks"],
                        releases=state["releases"], stale=state["stale"],duplicates=state["duplicates"],
                        peak=peak,drivePeak=peak_drive,changedFromR48=different,reference=original,
                        keysSHA256=hashlib.sha256(pcm).hexdigest(),mixSHA256=hashlib.sha256(mix).hexdigest()))
    print(case, "events",len(events)-begin,"peak",peak,"mix",summary[-1]["mixSHA256"][:12])


for name,tape in spec["cases"].items():
    check_case(name,tape)
assert len({r["mixSHA256"] for r in summary if r["case"] in ("pair","stale","fixed","roundtrip")}) == 1
assert len({r["mixSHA256"] for r in summary if r["case"] in ("stuck","overtaken")}) == 1
write("events",events)
write("windows",windows)
write("summary",summary)
print("Native and WASM identical. Checked all samples, event order and ownership.")
