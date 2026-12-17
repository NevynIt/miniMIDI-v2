"""Verify the program blocks and find the generated read-only disk in the actual UF2."""
from pathlib import Path
import struct
import sys

build = Path(sys.argv[1])
family = {"pico": 0xE48BFF56, "pico2": 0xE48BFF59}[sys.argv[2]]
uf2 = (build / "night_ferry.uf2").read_bytes()
drive = (build / "night_ferry_drive/drive_image.img").read_bytes().rstrip(b"\0")
flash = bytearray()

for pos in range(0, len(uf2), 512):
    a, b, flags, address, size, number, total, target = struct.unpack_from("<8I", uf2, pos)
    if (a, b) != (0x0A324655, 0x9E5D5157) or struct.unpack_from("<I", uf2, pos + 508)[0] != 0x0AB16F30:
        sys.exit(f"Invalid UF2 block at {pos}")
    # picotool can put a separate RP2350 compatibility block before the program.
    if pos == 0 and sys.argv[2] == "pico2" and target == 0xE48BFF57 and address == 0x10FFFF00:
        continue
    if not flags & 0x2000 or target != family or size != 256 or address != 0x10000000 + len(flash):
        sys.exit(f"Unexpected family, address or size at {pos}")
    if number != len(flash) // size or total - number != (len(uf2) - pos) // 512:
        sys.exit(f"Unexpected block order or count at {pos}")
    flash.extend(uf2[pos + 32:pos + 32 + size])

if not drive or flash.count(drive) != 1:
    sys.exit("Read-only volume differs from the packed UF2")
print(f"{sys.argv[2]} verified {len(flash) // 256} program blocks including {len(drive)} bytes of disk")
