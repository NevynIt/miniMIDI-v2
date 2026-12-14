#!/usr/bin/env python3
"""Read only cached 3-1 sysfs, no endpoint open; helper for a future released run."""
from hashlib import sha256
from pathlib import Path
import json
import sys
MODE, ADDRESS, PIN_HEX, RECEIPT_DIR = sys.argv[1:]
dest = Path(RECEIPT_DIR)
root = Path("/sys/bus/usb/devices/3-1").resolve(strict=True)
get = lambda n: (root / n).read_text().rstrip("\n")
scope = {
    "smoke-before": ("MiniMIDI V2 Slice 1 YD v1", "0101"),
    "r2-after": ("MiniMIDI V2 Reentry YD r2v1", "0201"),
}
product,bcd = scope[MODE]
idn = {"path":"3-1","vid":"cafe","pid":"4009","serial":"5044187858B16B0C","product":product,
       "bcdDevice":bcd,"config":1,"bus":3,"address":int(ADDRESS)}
fields={"vid":"idVendor","pid":"idProduct","serial":"serial","product":"product","config":"bConfigurationValue",
        "bus":"busnum","address":"devnum"}
for k,file in fields.items():
    assert get(file) == str(idn[k]), (k,get(file),idn[k])
raw = (root/"descriptors").read_bytes()
want = bytes.fromhex(Path(PIN_HEX).read_text())
assert len(raw)==185 and raw==want and raw[12:14] == bytes.fromhex(bcd)[::-1], "descriptor provenance mismatch"
(dest/f"{MODE}-descriptors.hex").write_text(raw.hex()+"\n")
strings={}
for num,expected in ((0,"Diagnostics"),(2,"Music")):
    sub=(root/f"3-1:1.{num}").resolve(strict=True)
    assert sub.parent == root, f"USB interface {num} has wrong parent"
    name=sub/"interface"
    actual=name.read_bytes()
    (dest/f"{MODE}-interface-{num}.txt").write_bytes(actual)
    assert actual.rstrip(b"\n")==expected.encode("ascii"), (num,actual)
    strings[str(num)]={"value":expected,"source":str(name)}
assert (root/"descriptors").read_bytes()==raw
assert all(get(file)==str(idn[k]) for k,file in fields.items()), "identity changed during descriptor check"
value=dict(usb=idn, descriptorSHA256=sha256(raw).hexdigest(), strings=strings)
(dest/f"{MODE}-identity.json").write_text(json.dumps(value)+"\n")
print(json.dumps(value))
