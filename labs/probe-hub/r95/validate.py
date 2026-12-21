"""Offline cross-check of the R95 handoff against the three firmware artifacts."""

from hashlib import sha256
import json
from pathlib import Path
import sys

lab = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(lab / "bringup/update"))
from upload import application

record = json.loads((lab / "r95/handoff.json").read_text())
assert record["round"] == "R95"
assert set(record["installed"]) == set("ABCD")
assert len({d["port"] for d in record["installed"].values()}) == 4
for role, board in record["installed"].items():
    image = (lab / "build/r95" / board["uf2"]).read_bytes()
    assert sha256(image).hexdigest() == board["sha256"], role
    if role == "D":
        data = application(image)
        assert len(data) == board["padded_bytes"]
        assert sha256(data).hexdigest() == board["padded_sha256"]
for name in ("host_power", "sd_pins", "audio_clocks", "speaker_permission"):
    assert record[name]["observed"] and record[name]["reported"]
for case in record["paths"].values():
    assert case["status"] in {"pass", "fail", "unknown", "absent"}
    assert case["test"] and case["observed"]
nets = record["shared_lines"]
assert len(nets["observed_on_all"]) == 7
for label, mask in nets["observed_on_all"].items():
    pin = int(label.split("GP")[1])
    assert int(mask, 16) == int(nets["idle_and_released"], 16) ^ (1 << pin)
state = record["release"]
assert not any(state["bridges"])
assert all(
    state[k] == 0
    for k in ("slot", "active", "queued", "pending", "audio_oe", "clients")
)
for asset in ("index.html", "bench.js", "bench.css"):
    text = (lab / "web" / asset).read_text()
    for b in [record["probe"], *record["installed"].values()]:
        assert b["uid"] not in text
print("R95 images, Delta contract, evidence, released state and public UID checks OK")
