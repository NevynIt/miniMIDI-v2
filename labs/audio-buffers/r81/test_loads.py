"""Adversarial offline replays of the timing and streaming checks."""

import json
from pathlib import Path
import archive as a
import aligned
import dense

path = Path(__file__).resolve().parent / "results"
records = a.common.unpack(path / "pad-rate.tar.xz")
cases = ["SP0856", "SP1029", "IAP0"]
for case in cases:
    a.common.one(case, records, aligned)

# The old fixture must keep its own sampling limits.
pad = records["IAP0/A"][:9300]
expected = [False] * 768
expected[64:96] = [True] * 32
try:
    dense.t.judge.pad(pad, "A", expected)
except ValueError as e:
    assert "pad sample rate" in str(e)
else:
    raise AssertionError("rate gate bypassed")


def rejected(case, change, reason):
    files = records.copy()
    key = case + "/manifest.json"
    manifest = json.loads(files[key])
    change(manifest, files)
    files[key] = json.dumps(manifest).encode()
    try:
        a.common.one(case, files, aligned)
    except ValueError as error:
        assert reason in str(error), str(error)
    else:
        raise AssertionError("incorrectly accepted " + reason)


def counter(field, value):
    def edit(m, files):
        phase = m["phases"][-1]
        phase["stats"]["B"]["load"][field] = phase["load"]["B"][field] = value

    return edit


for field, value, reason in [
    ("checked", 575999, "incomplete"),
    ("first", 0, "incomplete"),
    ("last", 0, "incomplete"),
    ("backlog", 124, "incomplete"),
    ("errors", 1, "incomplete"),
    ("f1", 1, "incomplete"),
    ("us", 11900000, "interval"),
    ("sampled", 575999, "early observations"),
    ("early", 1, "earlier sample"),
]:
    rejected("SP1029", counter(field, value), reason)


# Change the early trigger by two ticks and recompute the integrity hash.
# This must not be accepted as the observed single-tick lead.
def trigger(m, files):
    key = "SP0856/A"
    data = bytearray(files[key])
    start = 3 * a.REC
    x = int.from_bytes(data[start : start + 4], "little") | (48 << 24) | (48 << 18)
    data[start : start + 4] = x.to_bytes(4, "little")
    files[key] = bytes(data)
    rec = m["phases"][-1]["stats"]["A"]
    rec["hash"] = dense.t.judge.checksum(data[start : start + rec["size"]])


rejected("SP0856", trigger, "missing trigger")


def moved(m, files):
    key = "IAP0/A"
    data = bytearray(files[key])
    data[60:9300] = data[:9240]
    data[:60] = bytes(60)
    files[key] = bytes(data)
    m["phases"][0]["stats"]["A"]["hash"] = dense.t.judge.checksum(data[:9300])


rejected("IAP0", moved, "positions")
print(
    "Rejected stale counts, number errors, overrun, missing observations, bad trigger and moved pad windows"
)


# Both recorded first misses changed only the first sync bit. Check the
# preceding PCM16 bit against the measured 16-frame repeating pattern.
measured = json.loads((path / "loads.json").read_text())["runs"]
run = measured["GP1189"]
for board, count, index in [("B", 14516, 2580), ("C", 25099, 4)]:
    v = run["boards"][board]
    assert v["early"] == count and v["at"] == index
    assert v["old"] ^ v["expect"] == 0x8000 and v["expect"] & 0x8000
    last = run["prefix"][(index - 1) % 16][-1]
    assert last[:3] == [240, 16, "C"] and all(n % 2 == 0 for n in last[3:])
assert run["prefix"][4][0][3:] == [0xD22A] * 3
