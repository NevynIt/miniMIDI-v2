"""Reproduce the two-player input tape from local R48 objects and verify its R37 timebase."""
import csv
import hashlib
import io
import json
import lzma
from pathlib import Path
import subprocess
import tarfile

here = Path(__file__).resolve().parent
build = here.parent / "build-r75"
build.mkdir(exist_ok=True)
root = here.parents[2]
r37 = "827357d5287d2acb5d210ab2d373a57d53906498"
r48 = "731bd0779bee4eb83bd9dab91e300ff29beb204e"
r06 = "abd3ff60a6b21580c3ae4ae60e6d6bc8fa299aa4"


def blob(rev, path):
    return subprocess.check_output(["git", "show", f"{rev}:labs/{path}"], cwd=root)


def virtual(name):
    return blob(r48, "virtual-rig/r48/" + name)


def lane(name):
    return blob(r37, "audio-buffers/r37/results/" + name)


# Use the R48 receiver and oscillator unmodified. Keep their generator local.
for f in ("instrument.hpp", "ownership.hpp"):
    (build / f).write_bytes(virtual(f))
(build / "build/r48").mkdir(parents=True, exist_ok=True)
(build / "r48").mkdir(exist_ok=True)
subprocess.run(["python3", "-B", "-"], cwd=build / "r48", input=virtual("tone.py"), check=True)
for f in ("src/engine.cpp", "include/patchbay/engine.hpp"):
    assert blob(r06, "patchbay/" + f) == (here.parent / f).read_bytes(), "review engine change"
grant = list(csv.DictReader(io.StringIO(lane("maps.csv").decode())))[3]
assert (grant["epoch"], grant["manager"], grant["announced_slot"]) == ("4", "C", "2185")
move = int(grant["start_slot"])
assert move * 32 == int(grant["start_frame"]) == 70304

# R37 is an independent digital backing track. Check its full five seconds against R48.
planes = lzma.decompress(lane("reference.planes.xz"))
stream = bytearray(len(planes))
for i in range(32):
    stream[i::32] = planes[i * 240000 : (i + 1) * 240000]
assert hashlib.sha256(stream).hexdigest() == "60a70c5c31b27ffa152ead7eb6a2720242077e88deb628c569d20bcebd1ebe9a"
dry = bytearray(480000)
dry[0::2], dry[1::2] = stream[4::32], stream[5::32]
(build / "dry.pcm").write_bytes(dry)
cases = ("pair", "stale", "pedal", "stuck", "panic")
with tarfile.open(fileobj=io.BytesIO(virtual("results/expectations.tar.xz")), mode="r:xz") as tar:
    for case in cases:
        for ext in ("csv", "s16le"):
            name = f"{case}.{ext}"
            data = tar.extractfile(name).read()
            (build / name).write_bytes(data)
            if ext == "s16le" and case != "panic":
                assert data[::8] == dry[::2] and data[1::8] == dry[1::2]

events = virtual("results/events.csv")
(build / "r48-events.csv").write_bytes(events)
tapes = {k: [] for k in cases}
for e in csv.DictReader(io.StringIO(events.decode())):
    name, k = e["case"], int(e["slot"])
    assert int(e["frame"]) == 32*k
    if e["action"] != "input":
        if e["action"] == "move":
            assert k == move
        tapes[name].append(dict(slot=k, op=e["action"]))
        continue
    # Faults are injected on the receiver side of the link. No verdicts go into the player.
    op = "send"
    if (name, k) in {("stale", 2199), ("stale", 2201), ("stale", 2204), ("pedal", 2226), ("panic", 2401)}:
        op = "arrive"
    if name in ("stuck", "panic") and k == 2240:
        op = "drop"
    tapes[name].append(dict(slot=k, op=op, pc=int(e["pc"]), path=e["path"],
                            gen=int(e["generation"]), serial=int(e["serial"]), midi=e["midi"]))

# R75 additions. A delayed *current* release must work once, even after a stale
# copy of that serial on another link. Then reuse USB and try a fresh-looking old packet.
tapes["late"] = [dict(e) for e in tapes["stale"] if e["slot"] < 2210] + [
    dict(slot=2210, op="queue", pc=1, path="TDM", gen=2, serial=3, midi="903C00", due=2223),
    dict(slot=2227, op="arrive", pc=1, path="TDM", gen=2, serial=3, midi="803C00"),
    dict(tapes["pair"][-1])]
# Every packet arrives, but PC 2's controller change passes its queued release.
# Compare the entire waveform and owner history to the genuinely missing off.
tapes["overtaken"] = [dict(e) for e in tapes["stuck"] if e["slot"] < 2240] + [
    dict(slot=2240, op="queue", pc=2, path="TDM", gen=1, serial=3, midi="803C13", due=2253),
    dict(slot=2245, op="send", pc=2, path="TDM", gen=1, serial=4, midi="B04000")
] + [dict(e, serial=e["serial"] + int(e["pc"] == 2)) for e in tapes["stuck"] if e["slot"] > 2240]
tapes["roundtrip"] = [dict(e) for e in tapes["pair"][:3]] + [
    dict(slot=2200, op="reject"),
    dict(slot=2202, op="back"),
    dict(slot=2203, op="arrive", pc=1, path="USB", gen=1, serial=8, midi="803C00"),
    dict(slot=2210, op="send", pc=1, path="USB", gen=3, serial=3, midi="903C00"),
    dict(tapes["pair"][-1])]
# Same two attacks and releases with neither a move nor a processing change.
tapes["fixed"] = [dict(tapes["pair"][i]) for i in [0,1,3,4]]
tapes["fixed"][2].update(gen=1, path="USB")

out = dict(revision="unison-1", inputs=dict(r06=r06, r37=r37, r48=r48), hz=48000, framesPerSlot=32,
           slots=7500, grant=grant, start=["USB","TDM"], cases=tapes)
(build / "replay.json").write_text(json.dumps(out, indent=2) + "\n")
