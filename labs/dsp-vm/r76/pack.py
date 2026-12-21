"""Freeze the original files unchanged, in MMI1 file order, as the read-only card fixture."""
from pathlib import Path
import struct
import zlib

b = Path("build-r76")
root = b / "NIGHT 8"
index = (root / "set.mmi").read_bytes()
assert len(index) == 922 and struct.unpack_from("<HHHH", index, 12) == (12, 3, 10, 48)
pieces, names = [], []
for i in range(12):
    size, crc, at = struct.unpack_from("<III", index, 32+i*12)
    path = index[at:index.index(0,at)].decode()
    data = (root / path).read_bytes()
    assert size == len(data) and zlib.crc32(data) == crc
    pieces.append(data)
    names.append(path)
assert names[:4] == ["Keys/Reed.sf2","Bells/Halo.dspreset","Bells/Chime.wav","Kit/Pocket.dspreset"]
assert sum(map(len,pieces)) == 183414
with (b / "night.inc").open("w") as out:
    for name,data in [("mmi", index), ("originals", b"".join(pieces))]:
        print("alignas(4) inline constexpr unsigned char",name,"[] = {",file=out)
        for pos in range(0,len(data),48):
            print(",".join(map(str,data[pos:pos+48]))+",",file=out)
        print("};",file=out)
    offsets = [sum(map(len,pieces[:i])) for i in range(13)]
    print("inline constexpr unsigned offsets[] = {",",".join(map(str,offsets)),"};",file=out)
