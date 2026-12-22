"""A sparse, generated FAT16 volume for the read-only TinyUSB SDK driver test.

No system mounts. The input directory is the freshly made reference suite.
All the zero sectors in the extended smpl pool are holes in a regular file.
"""
from pathlib import Path
from struct import pack, pack_into, unpack_from

sector, cluster = 512, 32768
sectors = 2_000_000_000 // sector
data = (1 + 2 * 256 + 32) * sector
boot = bytearray(sector)
pack_into("<3s8sHBHBHHBHHHII", boot, 0, b"\xeb\x3c\x90", b"MMTEST  ",
          sector, cluster // sector, 1, 2, 512, 0, 248, 256, 63, 255, 0, sectors)
pack_into("<BBBI11s8s", boot, 36, 128, 0, 41, 134, b"MMEDIA LAB ", b"FAT16   ")
boot[510:] = b"\x55\xaa"
fat = bytearray(256 * sector)
pack_into("<HH", fat, 0, 0xfff8, 0xffff)
# Alternate clusters from the low and high ends of the volume. Every
# inter-cluster transition of every multi-cluster file is non-contiguous.
count = (sectors * sector - data) // cluster
clusters = iter((2 + n // 2 if not n % 2 else count + 1 - n // 2)
                for n in range(count))


def chain(n):
    ids = [next(clusters) for _ in range((n + cluster - 1) // cluster)]
    for i, current in enumerate(ids):
        nxt = ids[i+1] if i+1 < len(ids) else 0xffff
        pack_into("<H", fat, current*2, nxt)
    return ids


def write(ids, offset, b):
    while b:
        i, at = divmod(offset, cluster)
        n = min(len(b), cluster-at)
        disk.seek(data + (ids[i]-2)*cluster + at)
        disk.write(b[:n])
        b = b[n:]
        offset += n


def entry(name, index, directory, first, size):
    short = ("F%07d" % index + ("   " if directory else "DAT")).encode()
    checksum = 0
    for b in short:
        checksum = (((checksum >> 1) | (checksum << 7)) + b) & 255
    raw = name.encode("utf-16-le")
    assert len(raw) <= 510
    if len(raw) % 26:
        raw = (raw + b"\0\0").ljust((len(raw)+25)//26*26, b"\xff")
    body = bytearray()
    for i in reversed(range(len(raw)//26)):
        seq = i+1 + (64 if (i+1)*26 == len(raw) else 0)
        s = raw[i*26:(i+1)*26]
        body += pack("<B10sBB B12sH4s", seq, s[:10], 15, 0, checksum, s[10:22], 0, s[22:])
    return body + pack("<11sB14xHI", short, 16 if directory else 32, first, size)


def folder(items, parent=None):
    ids = chain(cluster) if parent is not None else []
    body = bytearray()
    if ids:
        for label, place in [(b".", ids[0]), (b"..", parent)]:
            body += pack("<11sB14xHI", label.ljust(11), 16, place, 0)
    for i, (name, value) in enumerate(items.items()):
        is_dir = isinstance(value, dict)
        if is_dir:
            first, size = folder(value, ids[0] if ids else 0), 0
        else:
            size = max(at+len(blob) for at, blob in value)
            parts = chain(size)
            for at, blob in value:
                write(parts, at, blob)
            first = parts[0] if parts else 0
        body += entry(name, i, is_dir, first, size)
    if ids:
        assert len(body) < cluster
        write(ids, 0, body)
        return ids[0]
    assert len(body) < 32*sector
    disk.seek(data-32*sector)
    disk.write(body)


def source(path):
    return [(0, Path(path).read_bytes())]


# Stretch only the sample pool. The selected sample headers and source
# offsets stay identical, with the phdr table now almost 2 GB away.
bank = bytearray(Path("Many.sf2").read_bytes())
padding = 1_960_000_000
cut = bank.index(b"pdta")-8
for at in [4, bank.index(b"sdta")-4, bank.index(b"smpl")+4]:
    pack_into("<I", bank, at, unpack_from("<I", bank, at)[0]+padding)
library = {"Reed.sf2": source("Keys/Reed.sf2"),
           "Copies": {str(i): {"Reed.sf2": source("Keys/Reed.sf2")} for i in range(6)},
           "Filler": {"Track %03d.txt" % i: [(0, b"")] for i in range(410)},
           "Archive.SF2": [(0, bank[:cut]), (cut+padding, bank[cut:])]}
nested = {"Dusk.dspreset": source("Dusk.dspreset"),
          "Waves": {"Dusk.wav": source("Waves/Dusk.wav")}}
for i in range(9):
    nested = {"Level %d" % i: nested}
library["鍵"*251] = nested
for path in Path("Grand hall").rglob("*"):
    if path.is_file():
        here = library
        for part in path.parts[:-1]:
            here = here.setdefault(part, {})
        here[path.name] = source(path)
with open("lab.img", "xb") as disk:
    disk.truncate(sectors*sector)
    disk.write(boot)
    folder(library)
    disk.seek(sector)
    disk.write(fat)
    disk.write(fat)
