"""Derive the musical inputs once. No timing changes inside the player."""
import csv
import json
from pathlib import Path
import zlib

out = Path("../build-r130")
fixtures = out / "labs/sequencer/r125/fixtures"
bank = (out / "labs/mmedia/r98/stage/BANK.BIN").read_bytes()
assert len(bank) == 64648 and zlib.crc32(bank) == 0xbf5ab681
(out / "bank.inc").write_text(",\n".join(",".join(map(str, bank[i:i+32])) for i in range(0, len(bank), 32)))

def memory(name):
    m = json.loads((fixtures / name).read_text())
    assert (m["rate"], m["length"], m["milliBpm"]) == (48000, 768000, 120000)
    assert all(tick == frame * 120 for _, frame, tick, *_ in m["rows"])
    return m["rows"]

played = memory("played-grid.json")
events = []
# The R125 trade replaces the source clip in the break. Retain all other
# played and quantised gates, including the final pedal and overlapping A4s.
for _, frame, _, src, status, key, value in played:
    if not 384000 <= frame < 576000:
        events.append((frame, 2, src, status, key, value))
with (fixtures / "trade.csv").open() as f:
    for row in csv.DictReader(f):
        i, frame, track, status, key, velocity = map(int, row.values())
        origin = played[i-1]
        assert origin[0] == i and [status, key, velocity] == origin[4:]
        assert 384000 <= frame < 576000
        # A note for Bravo is scheduled at the first echo, never in the dry lane.
        events.append((frame, track, 0, status, key, velocity))
        if track == 2:
            events.append((frame + 6000, 8, 0, status, key, velocity))
for _, frame, _, src, status, key, velocity in memory("delta.json"):
    events.append((frame, 9, src, status, key, velocity))

# A short original backing. Use the same hard break and return as R125.
for bar in (0, 1, 2, 3, 6, 7):
    start = bar * 96000
    for beat in range(4):
        t = start + beat * 24000
        # Kit notes are offsets from APC Live's kitRoot.
        events.extend([(t, 0, 0, 144, beat % 2, 94), (t+12000, 0, 0, 144, 2, 60)])
        pitch = (38, 41, 38, 36, 0, 0, 38, 38)[bar] + (7 if beat == 2 else 0)
        events.extend([(t, 1, 0, 144, pitch, 72), (t+12000, 1, 0, 128, pitch, 0)])
events.sort(key=lambda e: e[0])
assert sum(e[1] == 8 for e in events) == 8
assert sum(e[1] == 9 for e in events) == 8
(out / "score.inc").write_text("".join("{" + ",".join(map(str, e)) + "},\n" for e in events))
with (out / "score.csv").open("w") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(["frame", "part", "source", "status", "key", "value"])
    w.writerows(events)
