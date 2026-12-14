# Descriptor-only, before the independent PICOBOOT CMD_STATUS tool.
from pathlib import Path
import json
import re
import sys
import stat
p = Path("/sys/bus/usb/devices/3-1")
read = lambda name: (p / name).read_text().rstrip("\n")
assert (read("idVendor"), read("idProduct"), read("product"), read("bConfigurationValue")) == (
    "2e8a", "0003", "RP2 Boot", "1")
bus, addr, serial = int(read("busnum")), int(read("devnum")), read("serial")
assert bus == 3 and addr != int(sys.argv[1]) and 1 <= addr <= 127 and re.fullmatch(r"[0-9A-F]{12}", serial)
assert stat.S_ISCHR(Path(f"/dev/bus/usb/{bus:03d}/{addr:03d}").stat().st_mode)
raw = (p / "descriptors").read_bytes()
Path("rom-descriptors.hex").write_text(raw.hex() + "\n")
assert len(raw) >= 27 and raw[:2] == b"\x12\x01"
assert raw[8:14].hex() == "8a2e03000001" and raw[17] == 1
cfg = raw[18:]
assert cfg[:2] == b"\x09\x02" and int.from_bytes(cfg[2:4], "little") == len(cfg)
assert cfg[4:6] == b"\x01\x01"
i, interfaces, endpoints = 0, [], []
while i < len(cfg):
    ln, typ = cfg[i:i + 2]
    assert ln >= 2 and i + ln <= len(cfg)
    d = cfg[i:i + ln]
    if typ == 4:
        assert len(d) >= 9
        interfaces.append((d[2], d[3], d[4], d[5]))
    elif typ == 5:
        assert len(d) >= 7
        endpoints.append((d[2], d[3] & 3))
    i += ln
assert len(interfaces) == 1, interfaces
iface, alt, epcount, cls = interfaces[0]
assert (iface, alt, epcount, cls) == (0, 0, 2, 0xff), interfaces
assert sorted(endpoints) == [(0x03, 2), (0x84, 2)], endpoints
assert (p / "serial").read_text().strip() == serial and int(read("devnum")) == addr
out = dict(path="3-1", bus=bus, address=addr, vid="2e8a", pid="0003", product="RP2 Boot",
           serial=serial, bcdDevice="0100", config=1, interface=iface,
           vendorEndpoints=["03 bulk OUT", "84 bulk IN"], msc=False)
print(json.dumps(out))
Path("rom-args.txt").write_text(f"{addr} {serial} {iface}\n")
