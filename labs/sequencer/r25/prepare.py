"""Bind just the completed R24 pair to both offline renderers. No sibling checkout."""
import csv
import hashlib
import json
import math
from pathlib import Path

fixture = Path("r24/fixtures")
out = Path("build/r25")
out.mkdir(parents=True, exist_ok=True)
pins = {
    # labs/sequencer 7fff1c25ea95e6689f993d9ab2542e52cf443982
    "start.json": "502557ac42c774adcbbfbcf16e7a32b4ed2904d915260f7b8b6498c69159a24c",
    "take.csv": "e0db269bb362996146ee51e4abaaffcdb62cde2342e526cecd089cc45ee87046",
    "trace.csv": "f079534158c4f9b617b67c1bee0cf5fb39cdbc590ed069e3ba0c6ca675ddd8f4",
}
for name, digest in pins.items():
    if hashlib.sha256((fixture / name).read_bytes()).hexdigest() != digest:
        raise SystemExit(f"R24 afterimage-1 mismatch in {name}")

start = json.loads((fixture / "start.json").read_text())
with (fixture / "take.csv").open() as f:
    rows = list(csv.DictReader(f))

def fields(d, keys):
    return ", ".join(str(int(d[k])) for k in keys.split())

cpp = ["#pragma once", '#include "rack.hpp"', "namespace print25 {",
       "using namespace afterimage;",
       f"static_assert(hz == {start['hz']} && beat == {start['ticksPerQuarter']});",
       f"constexpr Frame cut = {start['startFrame']}, length = {start['lengthFrames']};",
       "inline bool load(Rack &r, Tape &t) {",
       "  r = Rack{};"]
for member, field in zip("bpm instrument effect group pc[0] pc[1] cc74[0] cc74[1] pan colour feedback knob pedal".split(),
                         "milliBpm instrument1 effect1 group1 pcA pcB cc74A cc74B pan colour feedback cc1 cc64".split()):
    cpp.append(f"  r.{member} = {start['controls'][field]};")
for member, name in (("keys", "held"), ("guests[0]", "guestA"), ("guests[1]", "guestB")):
    for key in start[name]:
        midi = fields(key, "status key velocity source")
        cpp.append(f"  r.{member}.observe(Gesture::midi({{{key['onFrame']}, 0, {{{midi}}}, "
                   f"Port({key['port']}), {key['track']}, 0}}));")
cpp.append("  t.reset(length);")
for row in rows:
    when = fields(row, "frame scoreTick")
    if row["kind"] == "midi":
        call = (f"midi({{{when}, {{{fields(row, 'status a b source')}}}, "
                f"Port({row['port']}), {fields(row, 'track origin')}}})")
    else:
        call = (f"cue({{{when}, {row['origin']}, CueKind::{row['kind'].title()}, "
                f"{fields(row, 'target value')}}}, {row['source']})")
    cpp.append(f"  if (!t.add(Gesture::{call}, {row['id']})) return false;")
cpp += ["  return r.complete();", "}"]

# Both targets consume the same rounded tables. No platform sin/pow in the audio path.
cpp += ["constexpr int16_t sine[] = {" + ",".join(
    str(round(32767 * math.sin(i * math.tau / 2048))) for i in range(2049)) + "};",
    "constexpr uint32_t increments[] = {" + ",".join(
        str(round((2**32) * 440 * 2**((i-69)/12) / start["hz"])) for i in range(128)) + "};",
    "} // namespace print25"]
(out / "score.hpp").write_text("\n".join(cpp) + "\n")
