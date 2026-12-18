"""Build a read-only offline Pico demo. Adapted from GridPico 2fa0706, MIT."""

import argparse
import hashlib
import re
import struct
from pathlib import Path

SECTOR = 512
SECTORS = 768
FAT_SECTORS = 3
ROOT_ENTRIES = 32
ROOT = 1 + 2 * FAT_SECTORS
DATA = ROOT + ROOT_ENTRIES * 32 // SECTOR
DOS_DATE = (20 << 9) | (1 << 5) | 1  # 2000-01-01


def set_fat(fat, cluster, value):
    offset = cluster + cluster // 2
    if cluster % 2 == 0:
        fat[offset] = value & 0xFF
        fat[offset + 1] = (fat[offset + 1] & 0xF0) | (value >> 8)
    else:
        fat[offset] = (fat[offset] & 0x0F) | ((value & 0xF) << 4)
        fat[offset + 1] = value >> 4


def entry(image, root, index, name, attr, first=0, size=0):
    at = root * SECTOR + index * 32
    image[at : at + 11] = name
    image[at + 11] = attr
    for date_offset in (16, 18, 24):
        struct.pack_into("<H", image, at + date_offset, DOS_DATE)
    struct.pack_into("<HI", image, at + 26, first, size)


def pack(assets, label="MINIMIDI"):
    if not re.fullmatch(r"[A-Z0-9_]{1,11}", label):
        raise ValueError("Use 1–11 uppercase letters, digits or underscores for the label")
    if len(assets) >= ROOT_ENTRIES:
        raise ValueError("Maximum 31 files")
    label = label.ljust(11).encode("ascii")
    # Keep the original small geometry for existing demos. The large FAT
    # covers 3,840 clusters and still fits within the FAT12 limit.
    clusters = sum((len(asset) + SECTOR - 1) // SECTOR for asset in assets.values())
    sectors, fat_sectors = (3840, 12) if clusters > SECTORS - DATA else (SECTORS, FAT_SECTORS)
    root = 1 + 2 * fat_sectors
    data = root + ROOT_ENTRIES * 32 // SECTOR
    image = bytearray(SECTOR * sectors)
    image[0:11] = b"\xeb\x3c\x90GRIDPICO"
    struct.pack_into(
        "<HBHBHHBHHHII",
        image,
        11,
        SECTOR,
        1,
        1,
        2,
        ROOT_ENTRIES,
        sectors,
        0xF8,
        fat_sectors,
        32,
        64,
        0,
        0,
    )
    struct.pack_into("<BBBI", image, 36, 0, 0, 0x29, 0)
    image[43:62] = label + b"FAT12   "
    image[62:66] = b"\xfa\xf4\xeb\xfd"  # Nonbootable: halt.
    image[510:512] = b"\x55\xaa"

    fat = bytearray(fat_sectors * SECTOR)
    set_fat(fat, 0, 0xFF8)
    set_fat(fat, 1, 0xFFF)
    entry(image, root, 0, label, 0x08)
    cluster = 2
    for index, (name, payload) in enumerate(assets.items(), start=1):
        if not re.fullmatch(r"[A-Z0-9_-]{1,8}\.[A-Z0-9_-]{1,3}", name):
            raise ValueError(f"Expected DOS 8.3 filename, got {name}")
        stem, suffix = name.split(".")
        first = cluster
        required = (len(payload) + SECTOR - 1) // SECTOR
        if required == 0 or (cluster - 2) + required > sectors - data:
            raise ValueError(f"{name} does not fit the FAT12 volume")
        for _ in range(required):
            set_fat(fat, cluster, cluster + 1 if cluster + 1 < first + required else 0xFFF)
            cluster += 1
        at = (data + first - 2) * SECTOR
        image[at : at + len(payload)] = payload
        entry(
            image,
            root,
            index,
            f"{stem:<8}{suffix:<3}".encode("ascii"),
            0x21,
            first,
            len(payload),
        )

    image[SECTOR : root * SECTOR] = fat + fat
    image[39:43] = hashlib.sha256(image).digest()[:4]
    return image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("header", type=Path)
    parser.add_argument("page", type=Path)
    parser.add_argument("extra", type=Path, nargs="*")
    parser.add_argument("--label", default="MINIMIDI")
    args = parser.parse_args()
    assets = {"START.HTM": args.page.read_bytes()}
    for path in args.extra:
        name = path.name.upper()
        if name in assets or name == "VERSION.TXT":
            parser.error(f"Reserved or duplicate name {name}")
        assets[name] = path.read_bytes()
    assets["VERSION.TXT"] = "".join(
        f"{hashlib.sha256(data).hexdigest()}  {name}\r\n" for name, data in assets.items()
    ).encode()
    image = pack(assets, args.label)
    args.header.with_suffix(".img").write_bytes(image)
    # Free clusters read as zero. They don't have to be stored in the UF2.
    data = image.rstrip(b"\0")
    lines = [",".join(map(str, data[i : i + 32])) for i in range(0, len(data), 32)]
    args.header.write_text(
        f"constexpr unsigned sectors={len(image) // SECTOR};\n"
        'alignas(4) static const uint8_t image[] __attribute__((section(".flashdata.pico_drive")))={\n'
        + ",\n".join(lines)
        + "\n};\n"
    )
    print(f"{args.label} · {len(data)} bytes in flash · {len(assets)} files")


if __name__ == "__main__":
    main()
