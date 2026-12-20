"""Compare the three-terminal rehearsal to the pinned R47 settings transcript."""

from pathlib import Path
import json

root = Path("build-r69")
events = [
    json.loads(row)
    for row in (root / "score/r47/fixtures/settings.jsonl").read_text().splitlines()
]
actual = [
    row
    for row in (root / "transcript.txt").read_text().splitlines()
    if row.startswith("@ ")
]
keys = "status recordStart revision armedTrack recordingTrack frame saved".split()
expected = ["@ " + " ".join(str(e[k]) for k in keys) for e in events[:-1]]
cold = events[-1]
expected.append(
    f"@ cold {cold['recordStart']} {json.dumps(cold['armed'])} {json.dumps(cold['running'])}"
)
if actual != expected:
    raise SystemExit(f"R47 mismatch {actual} vs {expected}")
print("Native and WASM match all", len(actual), "R47 snapshots")
