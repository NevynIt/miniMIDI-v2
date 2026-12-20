"""Read a pinned, clean copy of R04. Emit only local build inputs."""

import json
import sys
from hashlib import sha256
from pathlib import Path

lab = Path(__file__).resolve().parents[1]
build = lab / "build-r05"
r04 = Path(sys.argv[1]) / "r04" / "fixtures"
hashes = {
    "switch.txt": "0b11b691c073085b12c588cad8b0fbee269e6aec624b0576b8e7a73131a97012",
    "switch.sqc": "d85319ad24f09ffabf5d291c7fedb38985c222d1a5afa11e48da40f0f7a5ddca",
    "bindings.json": "58339af591354e3a6a3b776434f34d5bd8983c82661113490d0159dac37d1713",
    "trace.csv": "bab00522757034eb85fc309e022dd75abb32cb0873a10277f34af85542ea7cd0",
}
for name, expected in hashes.items():
    if sha256((r04 / name).read_bytes()).hexdigest() != expected:
        raise SystemExit(f"R04 glasshouse-1 discrepancy in {name}")
score = json.loads((r04 / "bindings.json").read_text())
cfg = json.loads((lab / "r05/bindings.json").read_text())
inputs = cfg["inputs"]
assert cfg["score"] == score["revision"] and cfg["hz"] == score["hz"] == 48000
assert cfg["domain"] == score["range"] == [-10000, 10000]
for name in ("Sweep", "Colour"):
    item = inputs[name]
    assert score["parameter"][str(item["parameter"])] == item["label"]
assert inputs["CC74"]["cc"] == 74 and inputs["Knob"]["cc"] == cfg["takeover"]["cc"]
out = cfg["outputs"]
params = {
    "low": -10000,
    "high": 10000,
    "sweepTarget": inputs["Sweep"]["parameter"],
    "colourTarget": inputs["Colour"]["parameter"],
    "colourReg": out["Glass.colour"]["reg"],
    "feedbackReg": out["Echo.feedback"]["reg"],
    "knobFrame": cfg["takeover"]["frame"],
    "knobRaw": cfg["takeover"]["value"],
    "slew": cfg["interpolation"]["frames"],
    "lead": cfg["peer"]["leadFrames"],
    "capacity": cfg["peer"]["queue"],
}
for key, lane, field in [
    ("colour", "Glass.colour", "sweep"),
    ("feedback", "Echo.feedback", "sweep"),
    ("pan", "Bus.pan", "sweep"),
    ("direct", "Glass.colour", "direct"),
]:
    a, b = out[lane][field]
    assert -10000 <= a <= 10000 and -10000 <= b <= 10000
    params[key + "0"], params[key + "1"] = a, b
assert all(type(x) is int for x in params.values()) and 0 < params["slew"] <= 48000
(build / "mapping.hpp").write_text(
    "#pragma once\nnamespace sweep {\n"
    + "".join(f"constexpr int {key} = {value};\n" for key, value in params.items())
    + "}\n"
)
data = ",".join(map(str, (r04 / "switch.sqc").read_bytes()))
examples = lab / "examples"
(build / "fixture.hpp").write_text(
    "#pragma once\nconstexpr unsigned char sqc[] = {"
    + data
    + "};\n"
    + 'constexpr char ensemble[] = R"rack('
    + (examples / "ensemble.rack").read_text()
    + ')rack";\n'
    + 'constexpr char delay[] = R"rack(@part Echo - mix\n'
    + (examples / "echo.dsp").read_text()
    + ')rack";\n'
)
