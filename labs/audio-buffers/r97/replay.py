"""Store the native replay once. Prove every range reproduces the sink's PCM."""
import gzip
import json
from pathlib import Path
import struct
import sys

here = Path(__file__).resolve().parent
result = here / "results"
build = here.parent / "build/r97"
pcm = (build / "bar.s16le").read_bytes()
assert len(pcm) == 2 * 48000 * 2 and not any(pcm[:96])
runs = {}
keys = "start end primes signal silence starved discarded panics peak hash".split()
for line in (build / "runs.txt").read_text().splitlines():
    name, *values = line.split()
    row = dict(zip(keys, map(int, values), strict=True))
    a, b = 96 * row["start"], 96 * row["end"]
    data = pcm[:a] + bytes(b - a) + (pcm[:len(pcm) - b] if row["panics"] else pcm[b:])
    fingerprint = 0
    for (sample,) in struct.iter_unpack("<h", data):
        fingerprint = ((fingerprint ^ sample) * 16777619) & 0xFFFFFFFF
    assert fingerprint == row["hash"], name
    runs[name] = row

assert runs["zeros"]["hash"] == runs["late"]["hash"]
assert runs["zeros"]["silence"] - runs["late"]["silence"] == runs["late"]["starved"] == 200
assert runs["panic"]["primes"] == runs["panic"]["discarded"] == 2
data = json.dumps(runs, indent=2) + "\n"
if sys.argv[1:] == ["--record"]:
    result.mkdir(exist_ok=True)
    (result / "bar.s16le.gz").write_bytes(gzip.compress(pcm, mtime=0))
    (result / "replay.json").write_text(data)
assert (result / "replay.json").read_text() == data
assert gzip.decompress((result / "bar.s16le.gz").read_bytes()) == pcm
print("Four native replays verified · identical 200 ms silence from two different causes")
