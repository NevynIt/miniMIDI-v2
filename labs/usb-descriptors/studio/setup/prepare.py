"""Pack R07's used patterns into Studio's three slots and put cues in flash."""
from hashlib import sha256
import json
from pathlib import Path
import struct
import zlib

root = Path(__file__).parent
studio = root.parent
files = [root / (name + ".lua") for name in ("light", "glass", "train", "ferry")]
scripts = [p.read_text("ascii") for p in (*files, studio / "parts/show.lua", studio / "afterglow.lua")]


def afterglow():
    score = (root / "afterglow.sqc").read_bytes()
    magic, period, loop, count = struct.unpack_from("<4sIBH", score)
    assert (magic, period, loop, count) == (b"SQC1", 92160000, 1, 72)
    cues = []
    for i in range(count):
        ident, at, kind, lane, value, duration, end, steps = struct.unpack_from(
            "<IIBHIIHH", score, 11 + i * 23
        )
        assert ident == i + 1 and kind == 4 and 3 <= lane <= 6
        cues.append(f"{{{at},K::Parameter,{lane},{value-10000},{duration},{end-10000},{steps}}}")
    src = score[11 + count * 23:]
    assert src[:9] == b"SQP1\x08\x08U\0\0"
    out = bytearray(src[:29])
    out[5] = 3
    out.extend(src[29:53])  # three scenes
    out.extend(src[93:269])  # eight track records
    for i in range(8):
        start = 269 + 216 * i
        out.extend(src[start:start + 81])
    for offset in range(1997, len(src), 21):
        row = bytearray(src[offset:offset+21])
        track, slot = divmod(row[12], 8)
        assert track < 8 and slot < 3
        row[12] = track * 3 + slot
        out.extend(row)
    assert len(out) == 877 + 85 * 21
    return out, cues


def project():
    p = json.loads((studio / "AFTER.MMS").read_text())
    data = bytes.fromhex(p["bytes"])
    assert data[:4] == b"MMS1" and zlib.crc32(data[8:]) == struct.unpack_from("<I", data, 4)[0]
    manifest = json.loads((root / "installed.json").read_text())
    start = 456
    for item, size in zip(manifest.values(), struct.unpack_from("<4I", data, 24), strict=True):
        assert (start, size) == (item["offset"], item["bytes"])
        assert sha256(data[start:start+size]).hexdigest() == item["sha256"]
        start += size
    script = scripts[5].encode("ascii")
    score, cues = afterglow()
    packed = bytearray(data[:start]) + script + score
    # Play + Tour. The Lua source is an editable recipe, never a resident job.
    struct.pack_into("<III", packed, 12, len(packed), 3, len(script))
    struct.pack_into("<I", packed, 40 + (19 + 9) * 4, 64)  # T8 -> Harmony
    struct.pack_into("<I", packed, 4, zlib.crc32(packed[8:]))
    p["bytes"] = packed.hex()
    p["editors"]["lua"]["source"] = scripts[5]
    return p, cues


def generate(folder):
    expected, cues = project()
    assert json.loads((studio / "AFTER.MMS").read_text()) == expected, "Run python3 studio/setup/prepare.py"
    (folder / "cues.inc").write_text(",\n".join(cues) + "\n")
    (folder / "scripts.inc").write_text(",\n".join(json.dumps(s) for s in scripts) + "\n")


if __name__ == "__main__":
    (studio / "AFTER.MMS").write_text(json.dumps(project()[0], indent=2, ensure_ascii=False) + "\n")
