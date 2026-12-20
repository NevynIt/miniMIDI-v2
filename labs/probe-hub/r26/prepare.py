"""Pin the two local, synthetic source fixtures. Generate R05's numeric bindings."""
import hashlib
import json
from pathlib import Path

lab = Path(__file__).resolve().parents[1]
out = lab / "build/r26"
out.mkdir(parents=True, exist_ok=True)
for path, digest in {
    "audio-buffers/src/engine.hpp": "d727d02f9784f70e8c3235fe08dbae33656343df91304fdf29e3ea3c657a9d27",
    "audio-buffers/src/music.hpp": "7493a4cc868b88c0ff47c8fdbfc00a46cdf8ad4eef89948b9a2d0b9833eef762",
    "audio-buffers/src/wire.hpp": "72857aeb4492a9beb6f391fdd8b95a5a7f9100abe55c1809ef809efe40c0d6d4",
    "dsp-vm/r05/control.hpp": "fcd6dac98c15e09b0f6f35de288898a51e981ccd1202d67af9666559e0d61d20",
    "dsp-vm/r05/bindings.json": "0729874ae0e5c1b6fbc5a732bef9be23dd12354304b67fc62b963393ef44792c",
}.items():
    if hashlib.sha256((lab.parent / path).read_bytes()).hexdigest() != digest:
        raise SystemExit(f"Review changed fixture {path} before comparing runs")

cfg = json.loads((lab.parent / "dsp-vm/r05/bindings.json").read_text())
params = dict(zip(("low", "high"), cfg["domain"]))
params.update(slew=cfg["interpolation"]["frames"], capacity=cfg["peer"]["queue"])
for key, lane, field in (
    ("colour", "Glass.colour", "sweep"),
    ("feedback", "Echo.feedback", "sweep"),
    ("pan", "Bus.pan", "sweep"),
    ("direct", "Glass.colour", "direct"),
):
    params[key+"0"], params[key+"1"] = cfg["outputs"][lane][field]
(out / "mapping.hpp").write_text(
    "#pragma once\nnamespace sweep {\n"
    + "".join(f"constexpr int {key} = {value};\n" for key, value in params.items())
    + "}\n"
)
