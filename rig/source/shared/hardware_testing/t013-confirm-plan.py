# Candidate-only descriptor guard, no MIDI/ACM file accesses.
from pathlib import Path
import json
import re
import sys
import subprocess

app = Path("/sys/bus/usb/devices/3-1")
original_address = int(sys.argv[1])
expected_current_address = int(sys.argv[2])
receipt_dir = Path(sys.argv[3])
usb = dict(path="3-1", vid="cafe", pid="4009", serial="5044187858B16B0C",
           product="MiniMIDI V2 Slice 1 YD v1", bcdDevice="0101", config=1)
read = lambda name: (app / name).read_text().rstrip("\n")
fields = {"vid":"idVendor", "pid":"idProduct", "serial":"serial", "product":"product", "config":"bConfigurationValue"}
for k, name in fields.items():
    assert read(name) == str(usb[k]), f"unexpected app {k} {read(name)!r}"
bus, addr = int(read("busnum")), int(read("devnum"))
assert bus == 3 and addr == expected_current_address and addr != original_address, (bus, addr, original_address)
raw = (app / "descriptors").read_bytes()
Path("fresh-descriptors.hex").write_text(raw.hex() + "\n")
first = (receipt_dir.parent / "T013-candidate-native" / "fresh-descriptors.hex").read_text()
assert bytes.fromhex(first) == raw, "current descriptor bytes differ from initial boot receipt"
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
parent = app.resolve(strict=True)
strings = {}
missing = False
for number, expected in ((0, "Diagnostics"), (2, "Music")):
    sub = (app / f"3-1:1.{number}").resolve(strict=True)
    assert sub.parent == parent, f"USB interface {number} is not under the exact 3-1 device"
    path = sub / "interface"
    try:
        actual = path.read_bytes()
    except FileNotFoundError:
        missing = True
        continue
    (receipt_dir / f"sysfs-interface-{number}.txt").write_bytes(actual)
    assert actual.rstrip(b"\n") == expected.encode(), f"USB interface {number}: unexpected string {actual!r}"
    strings[number] = {"value": expected, "source": str(path)}
if missing:
    # Selected live address has already been checked, including the complete binary descriptors.
    ls = subprocess.run(["lsusb", "-s", f"003:{addr:03d}", "-v"],
                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=5)
    (receipt_dir / "addressed-lsusb-v.txt").write_bytes(ls.stdout)
    assert ls.returncode == 0, f"addressed lsusb exit {ls.returncode}"
    for number, index, expect in ((0, 4, "Diagnostics"), (2, 5, "Music")):
        if number not in strings:
            assert re.search(fr"^\s*iInterface\s+{index}\s+{expect}\s*$",
                             ls.stdout.decode("utf8"), re.M), f"missing exact {expect} string"
            strings[number] = {"value": expect, "source": f"addressed-lsusb-v.txt: 003:{addr:03d}/iInterface {index}"}
assert int(read("devnum")) == expected_current_address and (app / "descriptors").read_bytes() == raw
assert all(read(name) == str(usb[k]) for k, name in fields.items()), "identity changed during string reads"
(receipt_dir / "interface-strings.json").write_text(json.dumps(strings, indent=2) + "\n")
print("live interface string evidence:", strings)
gen = dict(usb, bus=bus, address=addr)
print("candidate USB descriptor, topology, and fresh generation match:", gen)
print("interfaces:", interfaces, "endpoints:", endpoints)
plan = dict(
    candidate={"build":"T011-46918e5fe45c",
               "uf2Sha256":"0924ab614f7d2a4096c00e3a288226aeb9aa8919eee1ed9bc1c1ed37e13c5c8b"},
    profile=usb, generation=gen, maxGapUs=2100000, quietUs=250000, timeoutUs=2000000,
    refs={"buildLoad":"hardware_testing/T013-rom-load-native/{verified-load.log,picotool-load-raw.log}",
          "descriptors":"fresh-descriptors.hex + interface-strings.json (+ raw named source receipts)",
          "bindings":"capture.jsonl#bindings{Before,After}", "rawIO":"capture.jsonl#io",
          "lifecycle":"hardware_testing/T020-host-event-gap.md + capture.jsonl#lifecycle"})
Path("acquisition.json").write_text(json.dumps(plan) + "\n")
