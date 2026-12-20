"""Independent native and WebAssembly renders, with no audio I/O."""
import base64
import ctypes as ct
from hashlib import sha256
import json
import math
from pathlib import Path
import struct
import subprocess

app = ct.CDLL(str(Path("build/r26/ref.so").resolve()))
for name in "points events levels bins".split():
    getattr(app, name).restype = ct.c_void_p
cases = {
    "chord": [174976, 4096, 2, 0, 0, 4, 0],
    "cool": [174976, 4096, 2, 0, 0, 1, 0],
    "attack": [18944, 1024, 0, 1, 0, 1, 0],
    "echo": [31168, 2048, 1, 0, 0, 1, 0],
    "tie": [102912, 2048, 1, 1, 0, 1, 0],
    "burst": [174976, 4096, 3, 0, 0, 3, 1],
    "silence": [0, 512, 2, 1, 0, 4, 0],
}
extra = [[175149, 64 << k, k % 4, k % 2, k % 6, 8, 1] for k in range(8)]
extra += [[103200, 1024, 3, 0, p, 5, 0] for p in range(6)]
extra += [[240000-8192, 8192, 1, 1, 0, 8, 0], cases["chord"]]
invalid = [[-1,64,0,0,0,1,0], [239937,64,0,0,0,1,0], [1,65,0,0,0,1,0],
           [0,0,0,0,0,1,0], [0,16384,0,0,0,1,0], [0,64,256,1,0,1,0],
           [0,64,1,256,0,1,0], [0,64,1,1,256,1,0], [0,64,1,1,0,9,0], [0,64,1,1,0,1,2]]
args = list(cases.values()) + extra + invalid
wasm = json.loads(subprocess.check_output(["node","r26/parity.cjs"],input=json.dumps(args).encode()))
assert len(wasm) == len(args)
out = {}
for i, (q, w) in enumerate(zip(args, wasm)):
    ok = app.capture(*q)
    if q in invalid:
        assert not ok and w is None
        assert not any([app.points(), app.events(), app.rows(), app.drops(), app.levels(), app.bins(0)])
        continue
    assert ok and w and w["lost"] == app.drops()
    assert not app.bins(2) and app.retained() == 99356
    n = q[1]
    samples = ct.string_at(app.points(), n * 12)
    assert samples == base64.b64decode(w["samples"])
    events = [ct.string_at(app.events() + j * 16,13).hex() for j in range(app.rows())]
    assert events == w["events"]
    levels = list(struct.unpack("<12d",ct.string_at(app.levels(),96)))
    assert levels == w["levels"]
    for c in (0,1):
        nb = n//2+1
        native = struct.unpack(f"<{nb}f",ct.string_at(app.bins(c),4*nb))
        web = struct.unpack(f"<{nb}f",base64.b64decode(w["bins"][c]))
        assert max(abs(a-b) for a,b in zip(native,web)) < 1e-7
    if i < len(cases):
        out[list(cases)[i]] = dict(args=q, samples_sha256=sha256(samples).hexdigest(),
                                   events_sha256=sha256(bytes.fromhex("".join(events))).hexdigest(),
                                   rows=len(events), lost=app.drops(), clips=int(levels[8]),
                                   first_clip=int(levels[9]), changed=int(levels[10]))
assert out["chord"]["clips"] == 263 and out["chord"]["first_clip"] == 760
assert out["cool"]["clips"] == 0 and out["burst"]["lost"] == 48
assert out["echo"]["changed"] == 1824 and out["silence"]["changed"] == 0
print(json.dumps(out, indent=2))
