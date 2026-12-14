#!/usr/bin/env python3
"""T034 P1 v1 byte oracle only. Does not open USB or attest to transport."""
import argparse, hashlib, struct
from pathlib import Path

def packet(e, p):
    if not 1 <= e <= 15 or p < 0:
        raise ValueError("invalid epoch/packet")
    band = ((e & 1) << 15) | ((e >> 1) << 12)
    return struct.pack("<48H", *(band | ((48*p+i) & 0xfff) for i in range(48)))

def burst(e):
    return b"".join(packet(e,p) for p in range(64))

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("epoch", type=int)
    parser.add_argument("capture", nargs="?", type=Path)
    a = parser.parse_args()
    expected = burst(a.epoch)
    if a.capture is not None:
        got = a.capture.read_bytes()
        if got != expected:
            idx = next((i for i,(g,w) in enumerate(zip(got, expected)) if g!=w),
                       min(len(got), len(expected)))
            raise SystemExit(f"mismatch at byte {idx}, got {len(got)}, expected {len(expected)}")
    print(f"bytes={len(expected)} sha256={hashlib.sha256(expected).hexdigest()} (oracle only)")
