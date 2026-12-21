"""Rebuild browser-only 48 kHz mono previews from the lab fixtures."""
import gzip
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

lab = Path(__file__).resolve().parents[1]
web = lab / "r28/web"

def sampler():
    bank = (lab / "r41/full/results/candidate.bin").read_bytes()
    keys = struct.unpack_from("<720896h", bank, 16384)
    out = bytearray()
    for root, expected in [(48, 0x6b8e2237), (60, 0x604f4e8d)]:
        digest = 2166136261
        for step in (0, 5, 7, 0):
            offsets = [(root + step + k - 21)*8192 for k in (0, 4, 7, 12)]
            for t in range(8192):
                v = int(sum(keys[o+t] for o in offsets)/4)
                digest = ((digest ^ (v & 65535))*16777619) & 0xffffffff
                out.extend(struct.pack("<h", v))
        if digest != expected:
            raise ValueError("Sampler mix mismatch")
    return bytes(out)

def switchback():
    src = lab.parent / "audio-buffers/src/render.cpp"
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp)/"render"
        subprocess.run(["g++", "-std=c++20", "-O2", src, "-o", exe], check=True)
        raw = subprocess.check_output([exe, "2"])
    subprocess.run([sys.executable, "verify.py"], cwd=lab/"r23", input=raw, check=True)
    dry = [b for _, b, _, _ in struct.iter_unpack("<hhhh", raw)]
    return gzip.compress(struct.pack("<240000h", *dry), mtime=0)

if __name__ == "__main__":
    sampler()
    data = switchback()
    path = web / "switchback.pcm.gz"
    if "--check" in sys.argv:
        assert gzip.decompress(data) == gzip.decompress(path.read_bytes())
    else:
        path.write_bytes(data)
