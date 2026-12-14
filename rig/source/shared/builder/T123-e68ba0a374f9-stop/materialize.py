from hashlib import sha256
import json
from pathlib import Path
import sys

share, src = map(Path, sys.argv[1:3])
name = sys.argv[3]
def digest(raw):
    return sha256(raw).hexdigest()
def pairs(items):
    result = {}
    for key, value in items:
        if key in result:
            raise ValueError(f"duplicate JSON key: {key}")
        result[key] = value
    return result
raw = (share / f"integrator/{name}-filemap.json").read_bytes()
if digest(raw) != "f5e51c9ec226af9f80259564893825f5e49240991eee76dadd620641cd44b09f":
    raise ValueError("file map hash mismatch")
m = json.loads(raw, object_pairs_hook=pairs)
sums = (share / m["checksum"]).read_bytes()
if digest(sums) != "e68ba0a374f9da34de8810c078545aab947f7a52874c8496bba09774d43b0440" or digest(sums) != m["id"]:
    raise ValueError("source ID mismatch")
expected = {}
for e in m["entries"]:
    path = Path(e["scratch"])
    if path.is_absolute() or ".." in path.parts or path.parts[0] != "firmware" or path in expected:
        raise ValueError(f"invalid or duplicate destination: {path}")
    expected[path] = e
if len(expected) != 33:
    raise ValueError("missing or extra manifest entry")
if sums != "".join(f'{e["sha256"]}  {e["scratch"]}\n' for e in m["entries"]).encode():
    raise ValueError("file map and checksums disagree")
content = {}
for role, part in m["parts"].items():
    raw = (share / part["path"]).read_bytes()
    if digest(raw) != part["sha256"] or len(raw) != part["bytes"]:
        raise ValueError(f"part bytes changed: {role}")
    for path, text in json.loads(raw, object_pairs_hook=pairs).items():
        p = Path(path)
        data = text.encode("utf-8")
        if p in content or p not in expected or expected[p]["part"] != role:
            raise ValueError(f"extra or duplicate source: {p}")
        if digest(data) != expected[p]["sha256"]:
            raise ValueError(f"file hash mismatch: {p}")
        content[p] = data
if content.keys() != expected.keys():
    raise ValueError("missing snapshot source")
src.mkdir()
for path, data in content.items():
    out = src / path
    out.parent.mkdir(parents=True, exist_ok=True)
    with out.open("xb") as f:
        f.write(data)
