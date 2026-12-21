"""One-time USB install. Include a blank manifest so a previous app cannot autostart."""

from pathlib import Path
import struct
import sys


def bootstrap(image):
    if not 256 < len(image) <= 0xF000:
        raise ValueError("Resident does not fit the reserved area")
    body = image.ljust(65536, b"\xff")
    for i in range(256):
        block = bytearray(512)
        struct.pack_into(
            "<8I",
            block,
            0,
            0x0A324655,
            0x9E5D5157,
            0x2000,
            0x10000000 + i * 256,
            256,
            i,
            256,
            0xE48BFF56,
        )
        block[32:288] = body[256 * i : 256 * (i + 1)]
        struct.pack_into("<I", block, 508, 0x0AB16F30)
        yield block


if __name__ == "__main__":
    root = Path(sys.argv[1])
    (root / "bootstrap.uf2").write_bytes(b"".join(bootstrap((root / "resident.bin").read_bytes())))
