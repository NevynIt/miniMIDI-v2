"""Small reproducer on the actual R75 slot ABI. Run from labs/patchbay."""
import json
from pathlib import Path
import struct
import subprocess
import sys

tape = json.loads(Path("r75/replay.json").read_text())["cases"]["overtaken"]
if "--minimal" in sys.argv:
    tape = [e for e in tape if e.get("pc") == 2 and e["slot"] < 2300]
first = tape[0]["slot"]
data = bytearray((2255-first)*364)
for slot in range(first,2255):
    rows = [e for e in tape if e["slot"] == slot]
    edit = int(any(e["op"] == "move" for e in rows))
    notes = [e for e in rows if e.get("midi")]
    pos = (slot-first)*364
    struct.pack_into("<3I", data, pos, slot, edit, len(notes))
    for j,e in enumerate(notes):
        struct.pack_into("<7I", data, pos+12+j*28,
                         ["send","arrive","drop","queue"].index(e["op"]), e["pc"],
                         ["","USB","TDM"].index(e["path"]), e["gen"], e["serial"],
                         int(e["midi"],16), e.get("due",0))
out = subprocess.check_output([sys.argv[1]],input=data)
assert len(out)==(2255-first)*784
def at(k):
    return struct.unpack_from("<196i",out,(k-first)*784)
print("PC 2 C4 at slots 2245, 2253, 2254:",[at(k)[19]&1 for k in (2245,2253,2254)])
if '--before' in sys.argv:
    assert at(2253)[20] == 6 and at(2253)[19] == at(2254)[19] == 1 and any(at(2254)[36:68])
    print('Confirmed original rejection of release 3 and stuck C4')
    sys.exit(0)
if not (at(2245)[19]&1 and not at(2253)[19]&1 and not any(at(2254)[36:68])):
    sys.exit("FAIL: PC 2 C4 did not clear on delivery of note-off 3")
print("PASS: release cleared the C4 and the next slot is silent")
