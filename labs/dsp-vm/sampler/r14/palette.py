"""Combine two private R12 MMI1 indexes in host RAM. Never copy or change PCM."""

import struct
import zlib
from pathlib import Path

BUILD = Path(__file__).resolve().parents[2] / "build-sampler"


def require(condition):
    if not condition:
        raise ValueError("Unexpected R12 palette")


def palette():
    files, programs, zones = [], [], []
    strings = bytearray()

    def string(data, at):
        require(start <= at < len(data))
        offset = len(strings)
        strings.extend(data[at : data.index(0, at) + 1])
        return offset

    for name, expected in (("suite", (1, 9, 87)), ("bank2", (18, 2, 40))):
        data = (BUILD / (name + ".mmi")).read_bytes()
        magic, size, crc, nf, np, nz, stride, start = struct.unpack_from(
            "<4sII4HI", data
        )
        require(magic == b"MMI1" and size == len(data) and zlib.crc32(data[12:]) == crc)
        require(
            (nf, np, nz) == expected
            and stride == 48
            and start == 32 + 12 * (nf + np) + nz * 48
        )
        base = len(files)
        p = 32
        for _ in range(nf):
            length, checksum, at = struct.unpack_from("<III", data, p)
            files.append((length, checksum, string(data, at)))
            p += 12
        for _ in range(np):
            _, _, first, count, at = struct.unpack_from("<4HI", data, p)
            programs.append(
                (0, len(programs), len(zones) + first, count, string(data, at))
            )
            p += 12
        for _ in range(nz):
            zone = bytearray(data[p : p + 48])
            (i,) = struct.unpack_from("<H", zone, 20)
            require(i < nf)
            struct.pack_into("<H", zone, 20, i + base)
            zones.append(zone)
            p += 48

    offset = 32 + 12 * (len(files) + len(programs)) + 48 * len(zones)
    body = struct.pack("<4H3I", len(files), len(programs), len(zones), 48, offset, 0, 0)
    body += b"".join(struct.pack("<III", n, crc, offset + at) for n, crc, at in files)
    body += b"".join(struct.pack("<4HI", *p, offset + at) for *p, at in programs)
    body += b"".join(zones) + strings
    return struct.pack("<4sII", b"MMI1", len(body) + 12, zlib.crc32(body)) + body


if __name__ == "__main__":
    import sys

    if sys.stdout.isatty():
        raise SystemExit("Pipe this private index only to the local model")
    sys.stdout.buffer.write(palette())
