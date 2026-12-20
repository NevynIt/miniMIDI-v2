"""Consume the finished R05 fixture directly, with no sibling checkout or service."""

import csv
import hashlib
import json
from pathlib import Path

here = Path(__file__).resolve().parent
build = here.parent / "build-r27"
build.mkdir(exist_ok=True)
sweep = here.parent / "r05"
pins = {
    "control.hpp": "fcd6dac98c15e09b0f6f35de288898a51e981ccd1202d67af9666559e0d61d20",
    "bindings.json": "0729874ae0e5c1b6fbc5a732bef9be23dd12354304b67fc62b963393ef44792c",
    "results/trace.csv": "57b7c15c4a05478fa71c18a7cc6e9edf93b877b9897be1f1d4241d255ccafafa",
    "results/probe.csv": "76cd5c5cd9982a0aa06b06783c232dd5c3b64059bd0a0a09383aed01a89151a2",
}
for path, digest in pins.items():
    if hashlib.sha256((sweep / path).read_bytes()).hexdigest() != digest:
        raise SystemExit(f"R05 sweep-1 changed at {path}, compare with b7aeb688baa3")
cfg = json.loads((sweep / "bindings.json").read_text())
assert cfg["hz"] == 48000 and cfg["revision"] == "sweep-1"
out = cfg["outputs"]
params = {"slew": cfg["interpolation"]["frames"], "capacity": cfg["peer"]["queue"]}
for stem, pair in {
    "": cfg["domain"],
    "colour": out["Glass.colour"]["sweep"],
    "direct": out["Glass.colour"]["direct"],
    "feedback": out["Echo.feedback"]["sweep"],
    "pan": out["Bus.pan"]["sweep"],
}.items():
    for k, v in zip([stem + "0", stem + "1"] if stem else ["low", "high"], pair):
        params[k] = v
(build / "mapping.hpp").write_text(
    "#pragma once\nnamespace sweep {\n"
    + "".join(f"constexpr int {k} = {v};\n" for k, v in params.items())
    + "}\n"
)
with (sweep / "results/trace.csv").open() as f:
    rows = [r for r in csv.DictReader(f) if r["board"] == "A"]
notes = [round(2**32 * 440 * 2 ** ((key - 69) / 12) / cfg["hz"]) for key in range(128)]
with (build / "score.hpp").open("w") as f:
    f.write('#pragma once\n#include "control.hpp"\nnamespace undertow {\n')
    for run in ("takeover", "jump", "straight"):
        writes = [r for r in rows if r["run"] == run]
        times = [(int(r["frame"]), int(r["order"])) for r in writes]
        assert times == sorted(set(times)) and times
        f.write(f"constexpr sweep::Write {run}[] = {{\n")
        for r in writes:
            f.write("  {{{frame}, {order}, {raw}, sweep::{input}}},\n".format(**r))
        f.write("};\n")
    f.write("constexpr unsigned step[] = {" + ",".join(map(str, notes)) + "};\n")
    f.write(
        'constexpr char program[] = R"asm('
        + (here / "glass.dsp").read_text()
        + ')asm";\n}\n'
    )
