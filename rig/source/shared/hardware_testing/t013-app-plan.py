# Candidate-only descriptor guard, no MIDI/ACM file accesses.
from pathlib import Path
import json
import re
import sys

app = Path("/sys/bus/usb/devices/3-1")
original_address = int(sys.argv[1])
usb = dict(path="3-1", vid="cafe", pid="4009", serial="5044187858B16B0C",
           product="MiniMIDI V2 Slice 1 YD v1", bcdDevice="0101", config=1)
read = lambda name: (app / name).read_text().rstrip("\n")
fields = {"vid":"idVendor", "pid":"idProduct", "serial":"serial", "product":"product", "config":"bConfigurationValue"}
for k, name in fields.items():
    assert read(name) == str(usb[k]), f"unexpected app {k} {read(name)!r}"
bus, addr = int(read("busnum")), int(read("devnum"))
assert bus == 3 and addr != original_address, (bus, addr, original_address)
raw = (app / "descriptors").read_bytes()
Path("fresh-descriptors.hex").write_text(raw.hex() + "\n")
assert len(raw) >= 27 and raw[0:2] == b"\x12\x01"
assert raw[2:4] == b"\x00\x02" and raw[8:14].hex() == "feca09400101"
assert raw[7] == 64 and raw[17] == 1
cfg = raw[18:]
assert cfg[0:2] == b"\x09\x02" and int.from_bytes(cfg[2:4], "little") == len(cfg) == 167
assert cfg[4:6] == b"\x04\x01"
pos, interfaces, endpoints, iface = 0, [], {}, None
while pos < len(cfg):
    ln, typ = cfg[pos:pos+2]
    assert ln >= 2 and pos + ln <= len(cfg)
    d = cfg[pos:pos+ln]
    if typ == 4:
        iface = d[2]
        interfaces.append(tuple(d[2:8]))
        assert iface not in endpoints
        endpoints[iface] = []
    elif typ == 5:
        endpoints[iface].append((d[2], d[3] & 3, int.from_bytes(d[4:6], "little")))
    pos += ln
assert interfaces == [(0,0,1,2,2,0),(1,0,2,10,0,0),(2,0,0,1,1,0),(3,0,2,1,3,0)], interfaces
assert endpoints == {0:[(0x81,3,8)],1:[(0x02,2,64),(0x82,2,64)],2:[],3:[(0x03,2,64),(0x83,2,64)]}, endpoints
assert re.search(r"^\s*iInterface\s+\d+\s+Diagnostics\s*$", Path(sys.argv[2]).read_text(), re.M), "missing Diagnostics interface string"
assert re.search(r"^\s*iInterface\s+\d+\s+Music\s*$", Path(sys.argv[2]).read_text(), re.M), "missing Music interface string"
gen = dict(usb, bus=bus, address=addr)
print("candidate USB descriptor, topology, and fresh generation match:", gen)
print("interfaces:", interfaces, "endpoints:", endpoints)
plan = dict(
    candidate={"build":"T011-46918e5fe45c",
               "uf2Sha256":"0924ab614f7d2a4096c00e3a288226aeb9aa8919eee1ed9bc1c1ed37e13c5c8b"},
    profile=usb, generation=gen, maxGapUs=2100000, quietUs=250000, timeoutUs=2000000,
    refs={"buildLoad":"verified-load.log", "descriptors":"fresh-lsusb-v.txt + fresh-descriptors.hex",
          "bindings":"capture.jsonl#bindings{Before,After}", "rawIO":"capture.jsonl#io",
          "lifecycle":"load-events.jsonl + capture.jsonl#lifecycle"})
Path("acquisition.json").write_text(json.dumps(plan) + "\n")
