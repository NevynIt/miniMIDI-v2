"""Specific interop checks at a lease change, echo withdrawal and chord."""

import struct
import tempfile
from pathlib import Path
from replay import reference, trace, export, swap

data = reference()
rows = list(trace())


def sample(k, channel, offset=0):
    return struct.unpack_from("<h", data, 32 * (32 * k + offset) + 2 * channel)[0]


assert rows[1399]["down_switchback"] == "72"
assert sample(1400, 2) == 1369 and sample(1400, 3) == 0
assert rows[1610]["decision"] == "stale" and rows[1620]["offered_epoch"] == "3"
assert all(row["present"] == "BAB-ABAAAABBB---" for row in rows[1400:1632])
assert sample(1632, 3) == sample(1629, 2) == -1537
assert rows[2196]["owners"][0] == "B" and rows[2197]["owners"][0] == "C"
assert rows[2196]["down_switchback"] == rows[2197]["down_switchback"] == "62 69"
assert [(sample(2197, c, -1), sample(2197, c)) for c in (2, 3, 5)] == [
    (542, 471),
    (-2107, -2097),
    (84, 94),
]
assert rows[5555]["down_switchback"] == rows[5777]["down_switchback"] == "50 62 69 77"
assert sample(5555, 2) == -79 and sample(5777, 2) == 0 and sample(5777, 3) == -36
assert all(sample(5777, 2, j) == 0 for j in range(32))
# Verify all three projected streams and their wrap transitions. A zero
# sample on an allocated channel still occupies that channel.
with tempfile.TemporaryDirectory() as work:
    folder = Path(work) / "raw"
    export(data, folder)
    assert (folder / "lane.u16le").read_bytes() == data
    streams = [(folder / (s + ".pio")).read_bytes() for s in "ABC"]
    assert all(len(s) == len(data) for s in streams)
    combined = (folder / "lane.pio").read_bytes()
    assert combined == swap(data)
    for k, row in enumerate(rows):
        for c, writer in enumerate(row["present"]):
            for byte in range(2):
                start = k * 1024 + 2 * (c ^ 1) + byte
                span = slice(start, (k + 1) * 1024, 32)
                for role, stream in zip("ABC", streams):
                    assert stream[span] == (
                        combined[span] if role == writer else bytes(32)
                    )
print(
    "Verified all three projected wire images, 232 lost slots and held-note crossings."
)
