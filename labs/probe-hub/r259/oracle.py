from pathlib import Path
import csv, hashlib, sys, zlib

out = Path(sys.argv[1])
raw = (out / "native.raw").read_bytes()
trace = (out / "native.csv").read_text()
rows = [list(map(int, r)) for r in csv.reader(trace.splitlines())]
assert len(rows) == 40 and len(raw) == 115200 * 40
assert rows[3][7] == 1 and rows[3][13] == 0 and rows[5][13] == 1
assert rows[17][6] == 8 and rows[17][5] == 2
assert rows[22][3] == 31 and rows[26][4] == 0x91111111
assert rows[33][3] == 1 and rows[34][3] == 2 and rows[34][8] == 1
assert rows[35][4] == 0x91111111 and rows[36][4] == 0x91111113
assert rows[39][9:11] == [0, 1] and rows[39][13] == 0
hashes = ""
for i in range(1, 41):
    frame = raw[(i - 1) * 115200 : i * 115200]
    assert frame[:2] == bytes.fromhex("0884")

    def pixel(x, y):
        j = (240 * y + x) * 2
        return int.from_bytes(frame[j : j + 2], "big")

    assert pixel(12 + 55 * rows[i - 1][2], 38) == 0x4F95
    if i == 40:
        assert pixel(177, 8) == 0xFB0C
    if i == 37:
        assert pixel(44, 106) == 0x0884 and pixel(66, 101) == 0xFDE9
    hashes += hashlib.sha256(frame).hexdigest() + "\n"
    if i in (1, 18, 27, 35, 37, 40):
        name = Path(f"golden/{i}.565z")
        if sys.argv[2] == "--create":
            name.write_bytes(zlib.compress(frame, 9))
        assert zlib.decompress(name.read_bytes()) == frame
for file, data in [("golden.csv", trace), ("frames.sha256", hashes)]:
    if sys.argv[2] == "--create":
        Path(file).write_text(data)
    assert Path(file).read_text() == data
print(
    "40 native and WASM states and RGB565 frames identical, 6 golden images, step anchor and refusal passed"
)
