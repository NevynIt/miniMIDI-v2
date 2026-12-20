"""Upgrade the three-slot Studio project to eight-slot SQC1 without changing its tempo."""

import hashlib
import json, struct, zlib
from pathlib import Path
from struct import pack

studio = Path("build-r07/usb/studio")
data = bytes.fromhex(json.loads((studio / "AFTER.MMS").read_text())["bytes"])
magic, crc, _, length, _, size, *images = struct.unpack_from("<4s9I", data)
assert magic == b"MMS1" and length == len(data) and crc == zlib.crc32(data[8:])
start = 456 + sum(images)
assert data[start : start + size] == (studio / "afterglow.lua").read_bytes()
raw = data[start + size :]
assert raw[:9] == b"SQP1\x08\x03E\0\0" and len(raw) == 2326
step = 720000
period = 128 * step
head = bytearray(raw[:29])
head[5] = 8
serial = struct.unpack_from("<I", head, 13)[0]
scenes = bytearray(raw[29:53] + bytes([1]) * 40)
scenes[7::8] = bytes([1]) * 8  # keep track 7 through scene changes
patterns = bytearray()
for t in range(8):
    base = 229 + 81 * t
    patterns += raw[base : base + 81] + 5 * raw[base : base + 27]
struct.pack_into("<I", patterns, 7 * 8 * 27, period)
rows = bytearray(raw[877:])
for i in range(12, len(rows), 21):
    track, slot = divmod(rows[i], 3)
    assert track != 7
    rows[i] = 8 * track + slot

cues = []


def lane(at, target, value, duration=0, end=0):
    cues.append(
        pack(
            "<IIBHIIHH",
            len(cues) + 1,
            at * step,
            4,
            target,
            10000 + value,
            duration * step,
            10000 + end,
            duration,
        )
    )


for i, (root, scene) in enumerate(
    zip([50, 50, 48, 48, 46, 46, 45, 45], [0, 0, 1, 1, 0, 2, 1, 0])
):
    at = 16 * i
    lane(at, 3, scene)
    for offset, gate, note, velocity in [(0, 7, root, 74), (10, 4, root + 12, 55)]:
        lane(at + offset, 4, 127 if i in (0, 1, 6, 7) else 0)
        serial += 1
        rows += pack(
            "<III9B",
            serial,
            (at + offset) * step,
            gate * step,
            56,
            0,
            100,
            1,
            1,
            145,
            note,
            velocity,
            0,
        )
    lane(at, 5, 0, 8, 8)
    lane(at + 9, 5, 7, 6, 1)
    for j in range(0, 16, 4):
        lane(at + j, 6, 24 + 6 * (8 - abs(j - 8)))
struct.pack_into("<H", head, 6, len(rows) // 21)
struct.pack_into("<I", head, 13, serial)
score = (
    pack("<4sIBH", b"SQC1", period, 1, len(cues))
    + b"".join(cues)
    + head
    + scenes
    + raw[53:229]
    + patterns
    + rows
)
Path("build-r07/afterglow.sqc").write_bytes(score)

# Prepared project-local program identities. Payloads stay in the original host library.
manifest = {}
offset = 456
for name, n in zip(("bell", "pair", "chord", "Velvet"), images, strict=True):
    blob = data[offset : offset + n]
    assert n and len(blob) == n and blob[:3] == b"DVM"
    manifest[name] = {
        "offset": offset,
        "bytes": n,
        "sha256": hashlib.sha256(blob).hexdigest(),
    }
    offset += n
Path("build-r07/installed.json").write_text(json.dumps(manifest, indent=2) + "\n")
