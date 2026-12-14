#!/usr/bin/env python3
"""Offline only: derive the exact T012 BIN from Builder's cleared UF2."""
import argparse
import hashlib
from pathlib import Path
import struct
import sys

UF2_SHA = "0924ab614f7d2a4096c00e3a288226aeb9aa8919eee1ed9bc1c1ed37e13c5c8b"
BIN_SHA = "bca5db1e03529432de5335052caac9e5acde044c53bb22081fcabe979077862d"
START = 0x10000000
BLOCKS = 103
BIN_SIZE = 26296


def digest(blob):
    return hashlib.sha256(blob).hexdigest()


def extract(blob):
    if digest(blob) != UF2_SHA or len(blob) != 512 * BLOCKS:
        raise ValueError("input does not match the cleared T012 UF2 size/SHA-256")
    payload = bytearray()
    for i in range(BLOCKS):
        b = blob[i * 512:(i + 1) * 512]
        expected = (
            0x0A324655, 0x9E5D5157, 0x2000, START + i * 256, 256,
            i, BLOCKS, 0xE48BFF56,
        )
        if struct.unpack_from("<8I", b) != expected or b[-4:] != b"\x30\x6f\xb1\x0a":
            raise ValueError(f"unexpected RP2040 UF2 block {i} header/placement")
        payload.extend(b[32:288])
    binary = bytes(payload[:BIN_SIZE])
    if payload[BIN_SIZE:] != b"\0" * 72 or digest(binary) != BIN_SHA:
        raise ValueError("UF2 padding or reconstructed BIN disagrees with Builder's receipt")
    return binary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("uf2", type=Path)
    parser.add_argument("bin", type=Path, help="new file in bench scratch; refuses overwrite")
    args = parser.parse_args()
    try:
        binary = extract(args.uf2.read_bytes())
        with args.bin.open("xb") as destination:
            destination.write(binary)
    except (OSError, ValueError) as error:
        print(f"T015: {error}", file=sys.stderr)
        return 1
    print(f"UF2 SHA-256 {UF2_SHA}; {BLOCKS} contiguous RP2040 family blocks")
    print(f"BIN SHA-256 {BIN_SHA}; {BIN_SIZE} bytes at 0x{START:08x}..0x{START + BIN_SIZE - 1:08x}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
