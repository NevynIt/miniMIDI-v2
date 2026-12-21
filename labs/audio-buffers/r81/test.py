"""Regression cases for grouped physical captures, including boundary bits."""

import json
from archive import RESULTS, common, t
from judge import checksum, REC, ABC

data = common.unpack(RESULTS / "bounded.tar.xz")
case = "GP0203"
meta = json.loads(data[case + "/manifest.json"])
count = 0


def reject(change):
    global count
    edited = data.copy()
    report = json.loads(data[case + "/manifest.json"])
    change(edited, report)
    edited[case + "/manifest.json"] = json.dumps(report).encode()
    try:
        common.one(case, edited, t)
    except ValueError as ex:
        count += 1
        return str(ex)
    raise AssertionError("accepted corrupt record")


def flip(b, bit):
    # Recompute FNV to exercise the protocol decoder after the integrity check.
    def mutate(files, m):
        record = bytearray(files[case + "/" + b])
        start = 3 * REC + 32000
        shift = 28 - 4 * (bit % 8)
        record[start + 4 * (bit // 8) + shift // 8] ^= 1 << (shift % 8)
        m["phases"][3]["stats"][b]["wire"] = checksum(record[start : start + 1536])
        files[case + "/" + b] = record

    return mutate


def false_direction(files, m, bit):
    b = "B"
    raw = bytearray(files[case + "/" + b])
    start = 3 * REC
    high = t.judge.edges(raw[start : start + 31800], 16, True)
    # Force a B pulse on the archived direction record only.
    lows = t.judge.edges(raw[start : start + 31800], 4, False)
    first = t.judge.edges(raw[start : start + 31800], 8, True)[0]
    offset = min(range(len(lows)), key=lambda j: abs(lows[j] - first))
    j = lows[offset + bit] + 1
    assert j not in high and not raw[start + j] & 16
    raw[start + j] |= 16
    m["phases"][3]["stats"][b]["hash"] = checksum(raw[start : start + 31800])
    files[case + "/" + b] = raw


for b in ABC:
    for bit in (31, 32, 111, 116, 179, 184, 247, 248, 251, 256):
        assert "expected" in reject(flip(b, bit))
    assert "grant" in reject(lambda f, m: m["phases"][1]["stats"][b].update(yes=5))
    assert "driver" in reject(lambda f, m: m["phases"][3]["parked"][b].update(oe=16))
# In session 203, B releases after bit 179. C starts at 184.
assert "direction" in reject(lambda f, m: false_direction(f, m, 182))
assert "multiple enables" in reject(lambda f, m: false_direction(f, m, 184))
print(count, "corrupted boundary, vote and output records rejected")
