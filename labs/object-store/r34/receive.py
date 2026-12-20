"""Decode one S reply. Expose a new folder only after whole-kit verification."""
from pathlib import Path
import hashlib
import io
import os
import struct
import sys
import tempfile
import zlib
from image import names


def decode(wire):
    source = io.BytesIO(wire)

    def number(fmt):
        return struct.unpack(fmt, source.read(struct.calcsize(fmt)))[0]

    kit = {}
    for name in names:
        data = bytearray()
        while True:
            n = number('<H')
            if n == 65535:
                n = number('<H')
                html = source.read(n)
                if len(html) != n or source.read(1) or b'Studio unavailable' not in html:
                    raise ValueError('bad fallback')
                # Never run drive-supplied scripts on the recovery path.
                return None
            if n == 0:
                break
            if n > 2048 or len(data)+n > 2*1024*1024:
                raise ValueError('invalid length')
            data.extend(source.read(n))
        if not data or zlib.crc32(data) != number('<I'):
            raise ValueError('transport CRC')
        kit[name] = bytes(data)
    if source.read(1):
        raise ValueError('trailing bytes')
    manifest = ''.join(
        f'{k} {len(v)} {zlib.crc32(v):08x} {hashlib.sha256(v).hexdigest()}\n'
        for k, v in kit.items() if k != names[0]
    )
    if manifest.encode() != kit[names[0]]:
        raise ValueError('manifest mismatch')
    return kit


def extract(kit, dest):
    if dest.exists():
        raise FileExistsError(dest)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        stage = Path(tmp)/'snapshot'
        stage.mkdir()
        for name, data in kit.items():
            (stage/name).write_bytes(data)
        os.rename(stage, dest)


if __name__ == '__main__':
    kit = decode(sys.stdin.buffer.read(13*1024*1024))
    if not kit:
        sys.exit('Studio unavailable. Check the drive. No files extracted.')
    extract(kit, Path(sys.argv[1]))
