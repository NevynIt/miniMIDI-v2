"""Verify the frozen physical records used by the projections. No sibling checkout needed."""
import csv
import io
import json
import subprocess
from pathlib import Path


def load(rev, path):
    return json.loads(subprocess.check_output(["git","show",f"{rev}:labs/{path}"]))


for design in ("base","base-two-slot"):
    path = f"hardware/{design}/interface/connector_pinout.csv"
    data = subprocess.check_output(["git","show",f"cc9c782:{path}"],text=True)
    table = {row[2]: row[3:] for row in csv.reader(io.StringIO(data))}
    for line in ("BCLK","FS","MCU_D0","MCU_D1","MCU_D2","MCU_D3","CODEC_TX","CODEC_RX"):
        assert table[line] == [line]*4
    for line in ("CFG_SDA","CFG_SCL"):
        assert len(set(table[line])) == 4
    for i in range(3):
        assert table[f"HEIGHT{i}"] == ["GND"]*4
three = load("827357d5287d", "audio-buffers/r37/results/stats.json")
assert all([z[k] for k in ("slots","late","grants","stale","missing","invalid")] ==
           [7500,0,7,1,232,0] for z in three.values())
assert max(z["work"] for z in three.values()) == 538
miss = load("3a5842d90eb6", "probe-hub/r38/results/summary.json")["missed"]
assert (miss["multiple"],miss["opposed"]) == (304,181)
runs = load("c9f0fbe7274e", "audio-buffers/r67/results/summary.json")
exact = []
for k, group in runs.items():
    if k.startswith("control"):
        assert group["missed"]["multiple"] == 304 and group["loseC"]["audio_gaps"] == [0,10]
    else:
        assert group["interval"]["multiple"] == group["periodic"]["multiple"] == 32
    exact.extend(trial for name, trial in group.items()
                 if name not in ("base","missed","periodic","interval","pad"))
assert len(exact) == 84 and sum(t["scored"] for t in exact) == 231477
assert not any(t["wrong"] or t["multiple"] for t in exact)
assert sum(t.get("changes",0) for t in exact) == 1566
assert min(t["minimum"][0] for t in exact if t.get("minimum")) == 2624.512
assert min(t["sensitivity"] for t in exact if t.get("sensitivity")) == 2583.822

with Path("spread/results/bench.csv").open() as f:
    trial, = [r for r in csv.DictReader(f) if (r["board"],r["check"],r["mode"],r["width"]) ==
              ("A","fixed","1","12")]
assert [trial[k] for k in ("hash","work","rx","mix","peak","clips","differences")] == [
    "96b9018b","547","34","10","23654","0","0"]
out = Path("build-r70/results")
with (out / "score.csv").open() as f:
    score = list(csv.DictReader(f))
assert score[2]["digest"] == trial["hash"] and int(score[3]["clippedFrames"]) == 22
with (out / "swaps.csv").open() as f:
    swaps = list(csv.DictReader(f))
counts = [sum(int(s[k]) for s in swaps)
          for k in ("swaps","fullRefusals","heldFaults","continuousPairFrames","wrongFrames")]
assert counts == [272,272,544,315392,0]
print("R22, R37, R38 and R67 physical inputs verified. Swaps / refusals / faults / other pair-frames / wrong",counts)
