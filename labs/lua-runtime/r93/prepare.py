"""Use the R75 input tape. No user media or hardware recordings enter the replay."""

import json
import struct
from pathlib import Path

build = Path("build-r93")
p = build / "patch/build-r75"
replay = json.loads((p / "replay.json").read_text())
assert replay["revision"] == "unison-1"
assert replay["hz"] == 48000 and replay["framesPerSlot"] == 32
cut = json.loads((build / "r84.json").read_text())["windows"][1]
assert (cut["label"], cut["revision"], cut["frames"]) == ("Lost reply", 4, 35952)
a, b = 2144, 2272
bed = (p / "dry.pcm").read_bytes()[a * 64 : b * 64]
with (build / "tape.inc").open("w") as f:
    print(f"constexpr unsigned first = {a}, limit = {b};", file=f)
    print("constexpr int16_t bed[][32] = {", file=f)
    for row in struct.iter_unpack("<32h", bed):
        print("{" + ",".join(map(str, row)) + "},", file=f)
    print("};", file=f)
    print("constexpr Event tape[] = {", file=f)
    for e in replay["cases"]["stale"]:
        if e["op"] == "move":
            assert e["slot"] == 2197
            continue
        row = [
            e["slot"],
            int(e["op"] == "arrive"),
            e["gen"],
            e["serial"],
            e["pc"] - 1,
            "r48::" + e["path"],
            *bytes.fromhex(e["midi"]),
        ]
        print(
            "{"
            + ",".join(map(str, row[:2]))
            + ",{"
            + ",".join(map(str, row[2:]))
            + "}},",
            file=f,
        )
    print("};", file=f)
