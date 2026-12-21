"""Generate read-only instrument data from the pinned mMedia and Lua fixtures."""
import csv
import json
from pathlib import Path

out = Path("build/r94")
reed = out / "REED"
media = out / "labs/mmedia"


def asset(name):
    return json.loads((reed / name).read_bytes())


def values(nums):
    return ",".join(map(str, nums))


apc = asset("apc.json")
assert apc["picker"] == [98, 86, 24] and apc["reserved"]["knob"] == 8
assert [apc[k] for k in ("cable", "status", "increment", "decrement")] == [1, 176, 1, 127]
assert [k["cc"] for k in apc["knobs"]] == [48, 49, 50]
cc = (out / "cc.inc").read_text()
assert cc == "".join(f"{k['effectCC']}," for k in apc["knobs"])
keys = [k["key"] for k in apc["knobs"]]
assert keys == ["heat", "tone", "level"]
presets = [[p[k] for k in keys] for p in asset("presets.json")]
assert len(presets) == 3
assert [asset("state.json")[k] for k in keys] == presets[1] == [91, 47, 80]
assert asset("state.json")["revision"] == 1

with (out / "assets.hpp").open("w") as f:
    print("#pragma once\n#include <stdint.h>\nnamespace reed {", file=f)
    for name, file in [("sound", "Keys/Reed.sf2"), ("catalog", "REED.MMI")]:
        data = (reed / file).read_bytes()
        print(f"alignas(4) constexpr uint8_t {name}[]={{", file=f)
        for i in range(0, len(data), 32):
            print(values(data[i:i+32]) + ",", file=f)
        print("};", file=f)
    rows = ",".join("{" + values(row) + "}" for row in presets)
    print("constexpr unsigned presets[3][3]={" + rows + "};", file=f)
    print("constexpr unsigned cc[3]={" + cc + "};\n}", file=f)

trace = json.loads((media / "r46/events.json").read_text())
with (out / "labs/lua-runtime/r86/results/midi.csv").open() as f:
    reader = csv.reader(f)
    assert next(reader) == ["frame", "cable", "status", "data1", "data2"]
    reference = {
        "notes": [e for e in trace if e[1] == 0],
        "r86": [list(map(int, row)) for row in reader],
    }
(out / "reference.json").write_text(json.dumps(reference))
