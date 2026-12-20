"""Make a disposable Studio integration overlay. Never edit the USB checkout."""

import csv
import hashlib
import subprocess
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
lab = here.parent
usb = lab.parent / "usb-descriptors"
vm = usb / "ensemble/dsp-vm"
out = lab / "build-r18"
out.mkdir(exist_ok=True)
for entry in (here / "studio.sha256").read_text().splitlines():
    digest, path = entry.split()
    if hashlib.sha256((usb / path).read_bytes()).hexdigest() != digest:
        raise SystemExit(f"Studio dependency changed. Review {path} against 68a258c")
trace = here / "glasshouse.csv"
if (
    hashlib.sha256(trace.read_bytes()).hexdigest()
    != "bab00522757034eb85fc309e022dd75abb32cb0873a10277f34af85542ea7cd0"
):
    raise ValueError("Check R04 b7df872 glasshouse-1")
rows = list(csv.DictReader(trace.open()))
point = [r for r in rows if r["run"] == "straight" and r["frame"] == "288000"]
assert [r["kind"] for r in point] == [
    "tempo",
    "instrument",
    "effect",
    "routes",
    "parameter",
    "pc",
    "cc",
    "on",
]
assert [r["value"] for r in point[1:3]] == ["11", "21"]
assert not any(
    r["kind"] in ("effect", "instrument") and r["frame"] != "0"
    for r in rows
    if r["run"] == "jump"
)
# Only the slot-1 note/CC lane. Cue precedes all events at the same frame.
with (out / "score.inc").open("w") as f:
    for row in rows:
        at = int(row["frame"])
        if (
            row["run"] == "straight"
            and 264000 <= at < 403200
            and "slot1" in row["to"]
            and row["kind"] in ("on", "off", "cc")
        ):
            kind = {"on": "On", "off": "Off", "cc": "CC"}[row["kind"]]
            f.write(f"{{{at}, E::{kind}, 1, 1, {row['a']}, {row['b']}}},\n")
rack = (usb / "studio/parts/glass.rack").read_text()
a = rack.split("@part Tide Keys mix\n")[1]
b = a.replace("level, 185", "level, 39").replace("0.66141732", "0.91")
x = (
    (lab / "studio/velvet.dsp")
    .read_text()
    .replace("0.14 ratio", "0.048 ratio")
    .replace("0.22 ratio", "0.052 ratio")
)
y = x.replace("0.048 ratio", "0.003 ratio").replace("0.052 ratio", "0.011 ratio")
with (out / "sources.inc").open("w") as f:
    for source in [a, b, x, y, (lab / "studio/ember.dsp").read_text()]:
        f.write('R"PATCH(' + source + ')PATCH",\n')


# A single private friend for copy-on-boundary, an attack callback for
# steals, and a one-shot reattack for a fade into a different layout.
def overlay(src, dst, edits):
    text = src.read_text()
    for before, after in edits:
        if text.count(before) != 1:
            raise ValueError(f"{src} anchor changed: {before}")
        text = text.replace(before, after)
    dst.parent.mkdir(exist_ok=True, parents=True)
    dst.write_text(text)


inc = vm / "include/dsp"
overlay(
    inc / "vm.hpp",
    out / "dsp/vm.hpp",
    [("friend class Rack;", "friend class Rack;\n  friend struct LiveAccess;")],
)
overlay(
    inc / "rack.hpp",
    out / "dsp/rack.hpp",
    [
        (
            "class Rack {\npublic:",
            """class Rack {
  friend struct LiveAccess;
public:
  void *editContext = nullptr;
  void (*onAttack)(void *, Part &) = nullptr;
  bool reattack = false;""",
        )
    ],
)
overlay(
    usb / "studio/parts/fx.hpp",
    out / "fx.hpp",
    [("private:", "private:\n    friend struct EditMemory;")],
)
overlay(
    vm / "src/rack.cpp",
    out / "rack.cpp",
    [
        (
            "if (part.group == g && part.voice == v) {",
            """if (part.group == g && part.voice == v) {
      if (onAttack && hook == Hook::Attack) onAttack(editContext,part);""",
        ),
        (
            "if (phase == Setup || phase == Hooks) {",
            """if (phase == Setup && reattack) {
      reattack = false;
      auto &slots = instruments[0].voices;
      for (int v = 0; v < int(slots.size()); ++v)
        if (slots[v].mode == Voice::Key || slots[v].mode == Voice::Pedal)
          publish(0,v,Hook::Attack);
      phase = Hooks;
      continue;
    }
    if (phase == Setup || phase == Hooks) {""",
        ),
    ],
)
(out / "profile.h").write_text("#define MM_CHANNELS 2\n#define MM_MIDI_PORTS 2\n")
for script, args in [
    ("table.py", ["sine.inc", "1", "16"]),
    ("fm_table.py", ["fm.inc"]),
]:
    subprocess.run([sys.executable, vm / "tools" / script, *args], cwd=out, check=True)
