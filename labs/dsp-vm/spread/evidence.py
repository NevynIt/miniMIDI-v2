"""Re-render the public R22 score offline. Read numerical summaries only."""

import csv
from hashlib import sha256
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parent
with (root / "results/bench.csv").open() as source:
    rows = list(csv.DictReader(source))
verified = 0
assert len(rows) % 3 == 0
for a, b, c in zip(rows[::3], rows[1::3], rows[2::3]):
    assert [z["board"] for z in (a, b, c)] == list("ABC")
    assert all(z["pio"] == "0" for z in (a, b, c))
    for field in ("check", "mode", "width"):
        assert a[field] == b[field] == c[field]
    m, w = int(a["mode"]), int(a["width"])
    if a["end"] != "1":
        assert (a["check"], m, w, a["end"], a["slots"]) == ("fixed", 0, 7, "5", "1292")
        assert b["end"] == c["end"] == "3" and not a["sha256"]
        continue
    with tempfile.TemporaryDirectory() as tmp:
        pcm = Path(tmp) / "expected.pcm"
        summary = subprocess.check_output(
            [root.parent / "build-r22/spread", str(m), str(w), pcm], text=True
        )
        reference = dict(field.split("=") for field in summary.split())
        data = pcm.read_bytes()
        assert len(data) == 172800
        expected = sha256(data).hexdigest()
    if a["differences"] != "0":
        assert (a["check"], m, w, a["late"], a["differences"]) == ("generic", 1, 12, "38", "6141")
        assert b["missing"] == c["missing"] == a["late"] and a["sha256"] != expected
        continue
    assert a["sha256"] == expected
    for field in ("first", "hash", "peak", "clips", "retired", "sustained", "ignored"):
        assert a[field] == reference[field]
    assert a["stolen"] == reference["steals"] == "2" and a["jump"] == reference["cut_step"]
    assert a["missing"] == ("1200" if m == 2 else "0")
    for i, z in enumerate([a, b, c]):
        assert z["late"] == "0"
        if m == 2 and i == 2:
            assert z["end"] == "6" and z["slots"] == "2101" and z["active"] == "1"
            continue
        assert z["active"] == "0" and z["slots"] == "3300"
        for field, total in (("attacks", "on"), ("releases", "off")):
            counts = list(map(int, reference[total].split(",")))
            assert int(z[field]) == (counts[i] if m else sum(counts) if i == 0 else 0)
    verified += 1
print(
    verified,
    "physical PCM digests and voice counts match. Confirmed the two recorded overload cases.",
)
assert verified == 11
