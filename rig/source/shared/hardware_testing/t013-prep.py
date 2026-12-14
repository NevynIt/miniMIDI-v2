# Offline transformation: independently guard every address/size/family and both hashes.
from hashlib import sha256
from pathlib import Path
import struct
import sys
uf2 = Path(sys.argv[1]).read_bytes()
assert len(uf2) == 103 * 512
assert sha256(uf2).hexdigest() == "0924ab614f7d2a4096c00e3a288226aeb9aa8919eee1ed9bc1c1ed37e13c5c8b"
raw = bytearray()
for n in range(103):
    b = uf2[n * 512:(n + 1) * 512]
    assert struct.unpack_from("<8I", b) == (0x0a324655, 0x9e5d5157, 0x2000, 0x10000000 + n * 256, 256, n, 103, 0xe48bff56)
    assert struct.unpack_from("<I", b, 508) == (0x0ab16f30,)
    raw.extend(b[32:288])
assert len(raw) == 0x6700 and raw[-72:] == bytes(72)
assert sha256(raw[:-72]).hexdigest() == "bca5db1e03529432de5335052caac9e5acde044c53bb22081fcabe979077862d"
assert sha256(raw).hexdigest() == "828384816ea5098a660a4c895ba2c9d9a50e6e7f046cdd2a2fdfdef742d9cf13"
with Path(sys.argv[2]).open("xb") as f:
    f.write(raw)
print("approved RP2040 UF2 -> 0x6700 exact bytes at 0x10000000 (including 72 zero pad bytes)")
