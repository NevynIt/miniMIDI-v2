"""Combine one fixed selector and the same Studio linked for two physical addresses."""

import struct
from pathlib import Path
from upload import (
    BASE,
    END,
    FAMILY,
    MAGIC,
    META,
    PAGE,
    SECTOR,
    STAMP,
    XIP,
    header,
    inspect_uf2,
    sha,
)

build = Path("build/r80")
output = Path("artifacts/miniMIDI-WeAct-Studio.uf2")
raw = (build / "a/selector.bin").read_bytes()
assert raw == (build / "b/selector.bin").read_bytes()
pos = META[0] - PAGE
assert 256 < len(raw) <= pos
selector = raw.ljust(pos, b"\xff")
selector += (STAMP + sha(selector)).ljust(PAGE, b"\xff")
images = []
for i, slot in enumerate("ab"):
    binary = (build / slot / "mm_usb.bin").read_bytes()
    image = binary + b"\xff" * (-len(binary) % SECTOR)
    images.append(image)
    selector += header(image, i)
    print(
        slot,
        "raw",
        len(binary),
        "sector padded",
        len(image),
        "sha256",
        sha(image).hex(),
    )

# Jill's WeAct is unpartitioned. Omit the optional RP2350-E10 absolute
# workaround, which erases the last flash sector on A2. Emit only ARM-S
# pages for the selector, two journals and two apps. Skip the project area.
out = bytearray()
parts = [(0, selector), *zip(BASE, images)]
count = sum(len(data) // PAGE for _, data in parts)
index = 0
for origin, data in parts:
    for off in range(0, len(data), PAGE):
        out += struct.pack(
            "<8I", *MAGIC, 0x2000, XIP + origin + off, PAGE, index, count, FAMILY
        )
        out += data[off : off + PAGE] + bytes(220) + struct.pack("<I", END)
        index += 1
assert inspect_uf2(out) == tuple(images)
output.parent.mkdir(exist_ok=True)
output.write_bytes(out)
print(output, len(out), "bytes", sha(out).hex())
