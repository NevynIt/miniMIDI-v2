"""Decode the firmware's packed queues, independent of the wiring."""

import re, sys
import trial as t

tokens = {}
for line in sys.stdin:
    name, b, s = line.split()
    assert len(s) == 3072 and set(s) <= set("01-")
    tokens.setdefault(name, {})[b] = s
assert sorted(tokens) == t.SHARED[:12]
for name, rows in tokens.items():
    signals = {b: [c != "-" for c in seq] for b, seq in rows.items()}
    counts_by_bit = [sum(col) for col in zip(*signals.values())]
    assert max(counts_by_bit) == 1
    active = "".join("x" if n else "-" for n in counts_by_bit)
    wire = "".join(
        next((v for v in column if v != "-"), "0") for column in zip(*rows.values())
    )
    lanes = {b: {"A": wire} for b in t.ABC}
    frames = t.score(name, signals, lanes)
    gap, counts, tail = t.layout(name)
    assert sum(counts) == (256 - 32 - 3 * gap) // 16
    for i, parts in enumerate(frames):
        assert sum(w == 16 for _, w, *_ in parts) == sum(counts)
        gaps = re.findall(r"-+", active[i * 256 : i * 256 + 256])
        assert [len(g) for g in gaps] == [gap] * 3
print(len(tokens) * 12, "frames independently decoded, including all wrap gaps")
