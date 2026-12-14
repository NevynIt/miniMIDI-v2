# Physical BOOTSEL descriptor guard; no libusb opens or MSC use.
from pathlib import Path
import json
import re
import stat
import sys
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
assert cfg[4] in (1, 2) and cfg[5] == 1
pos, ifaces, endpoints, iface = 0, {}, {}, None
while pos < len(cfg):
    ln, typ = cfg[pos:pos + 2]
    assert ln >= 2 and pos + ln <= len(cfg)
    d = cfg[pos:pos + ln]
    if typ == 4:
        assert len(d) >= 9 and d[3] == 0
        iface = d[2]
        assert iface not in ifaces
        ifaces[iface] = dict(epcount=d[4], cls=d[5], sub=d[6], proto=d[7])
        endpoints[iface] = []
    elif typ == 5:
        assert len(d) >= 7 and iface is not None
        endpoints[iface].append((d[2], d[3] & 3))
    pos += ln
assert sorted(ifaces) == list(range(cfg[4])), ifaces
assert all(x["epcount"] == len(endpoints[k]) == 2 for k, x in ifaces.items())
vendor = [k for k, x in ifaces.items() if x["cls"] == 0xff]
assert len(vendor) == 1, ifaces
v = vendor[0]
assert sorted(endpoints[v]) == [(0x03, 2), (0x84, 2)], endpoints[v]
msc = [k for k, x in ifaces.items() if x["cls"] == 0x08]
assert len(msc) + 1 == len(ifaces), ifaces
if msc:
    x = ifaces[msc[0]]
    assert (x["sub"], x["proto"]) == (0x06, 0x50)
assert (read("serial"), int(read("devnum"))) == (serial, addr)
out = dict(path="3-1", bus=bus, address=addr, vid="2e8a", pid="0003", product="RP2 Boot",
           serial=serial, bcdDevice="0100", config=1, interface=v, interfaces=ifaces,
           endpoints=endpoints, mscPresent=bool(msc))
print(json.dumps(out))
Path("rom-args.txt").write_text(f"{addr} {serial} {v}\n")
