"""Reproduce the published checksums and time spans offline. No USB client."""

from array import array
import hashlib
import json
from pathlib import Path
import sys
from analyze import parse, settings

lab = Path(__file__).resolve().parents[1]
res = lab / "r84/results"
report = json.loads((res / "summary.json").read_text())
events = [json.loads(line) for line in (res / "events.jsonl").read_text().splitlines()]
ui = [e for e in events if e["kind"] == "ui"]
ref = (lab / "build/r84/glass.s16").read_bytes()
assert report["settings"] == settings(
    res, lab / "build/r84/lua/build-r69/score/r47/fixtures/settings.jsonl"
)
before = next(parse(e["scope"]) for e in ui if "input=1" in e.get("scope", ""))
end = parse(ui[-2]["scope"])
assert before == report["baseline"] and end == report["final"]
assert end["active"] * 48 == report["played"] == end["played"] - before["played"]
assert (
    end["input"] == end["late"] == end["sofErrors"] == end["short"] == end["drops"] == 0
)
assert end["transport"] == before["transport"] + 2
assert end["elapsed"] == report["timing"]["elapsedUs"]
assert abs(end["elapsed"] - 1000 * end["active"]) < 1000
assert end["worst"] < 1000
assert end["closes"] - before["closes"] == end["opens"] - before["opens"] == 3
pcm = ref[: 4 * report["played"]]
assert hashlib.sha256(pcm).hexdigest() == report["pcmSHA256"]
words = array("h", pcm)
if sys.byteorder != "little":
    words.byteswap()
h = 2166136261
for word in words:
    h = ((h ^ (word & 65535)) * 16777619) & 0xFFFFFFFF
assert h == end["hash"] == int(report["fnv"], 16)
links = [e for e in ui if e["action"] == "link" and "input=1" in e.get("scope", "")]
for e, w in zip(links, report["windows"], strict=True):
    m = parse(e["scope"])
    assert w["begin"] == m["down"] - before["played"]
    assert w["end"] == m["up"] - before["played"]
    assert w["revision"] == int(e["current"].split()[2])
    assert w["ms"] * 48 == w["end"] - w["begin"] == w["frames"]
    frames = pcm[w["begin"] * 4 : w["end"] * 4]
    assert (
        sum(frames[i : i + 4] != bytes(4) for i in range(0, len(frames), 4))
        == w["nonzero"]
    )
print("R84 recorded transcript, fixture, native PCM checksum and 3 DTR spans agree.")
