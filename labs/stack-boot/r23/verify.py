"""Reconstruct the physical window from R02's uninterrupted +2 reference."""
import csv
import gzip
import hashlib
from pathlib import Path
import struct
import sys

source = Path("../../audio-buffers/docs/results")
frames = list(struct.iter_unpack("<hhhh", sys.stdin.buffer.read()))
assert len(frames) == 240000
with gzip.open(source / "base2.csv.gz", "rt") as trace:
    rows = list(csv.DictReader(trace))
assert len(rows) == 7500
for k, row in enumerate(rows):
    for i, name in enumerate(("dry_peak", "bypass_peak", "echo_peak")):
        assert max(abs(f[i]) for f in frames[k*32:k*32+32]) == int(row[name])
# Until the first fresh repeat the recovered wet signal equals aligned dry.
samples = [f[1] if 1400*32 <= j < (1632+375)*32 else f[2]
           for j, f in enumerate(frames)]
window = samples[600*32:2700*32]
packed = struct.pack("<67200h", *window)
digest = hashlib.sha256(packed).hexdigest()
assert f"201 SHA256 {digest} different frames 0 max error 0" in Path("handback.txt").read_text()
if len(sys.argv)>1:
    assert packed == Path(sys.argv[1]).read_bytes()
print("R02 independent recovery", digest)
for i, label in [(1,"dry"),(2,"wet")]:
    run = longest = start = changed = 0
    for j in range(1400*32,2007*32):
        changed += samples[j]!=frames[j][i]
        run = run+1 if not samples[j] and frames[j][i] else 0
        if run > longest:
            longest, start = run, j+1-run
    print(label, "changed", changed, "longest missing nonzero run", longest, "from", start)
for external in (0, 8*1024*1024):
    # Capacity model only. Keep the 2100-slot window in internal SRAM.
    spill = len(samples)*2-len(packed)
    print("RP2350 PSRAM", external, "full mono extension bytes", spill if external>=spill else 0,
          "retained frames", len(samples) if external>=spill else len(window))
