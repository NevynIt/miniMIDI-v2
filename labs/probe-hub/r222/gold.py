"""Independent row-major raster and vertical-page packer."""

import hashlib, re, sys
from pathlib import Path

cols = list(map(int, re.findall(r"\d+", Path("font.inc").read_text().split("=")[1])))
assert len(cols) == 180
font = {
    ch: cols[i * 5 : i * 5 + 5]
    for i, ch in enumerate("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")
}
font[" "] = [0] * 5


def lines(i):
    rows = [
        "  MINIMIDI   PLAYER",
        "",
        "  PICK    SF2 PIANO",
        "          DS  BELLS",
        "",
        "  LIVE    SF2 PIANO",
        "  VOICES  02",
        "  PLAY       BAR 008",
    ]
    if i in (1, 2):
        rows[2:4] = ["          SF2 PIANO", "  PICK    DS  BELLS"]
    if i == 2:
        rows[5:] = ["  LIVE    DS  BELLS", "  VOICES  04", "  PLAY       BAR 009"]
    if i == 3:
        rows[2:] = [
            "       PANIC",
            "",
            "    VOICES CLEARED",
            "",
            "  PRESS PLAY TO ARM",
            "  STOP",
        ]
    if i == 4:
        rows = [
            "  BIOS    RECOVERY",
            "",
            "  SYSTEM CHECK",
            "",
            "  USB     READY",
            "  BOOT    MANUAL",
            "",
            "  WAITING",
        ]
    return rows, [0, [2, 3, 3, 2, -1][i]]


def raster(i):
    rows, inverted = lines(i)
    image = [[0] * 128 for _ in range(64)]
    for y, line in enumerate(rows):
        assert len(line) <= 21
        for x, ch in enumerate(line):
            for j, v in enumerate(font[ch]):
                for k in range(7):
                    image[y * 8 + k][x * 6 + j + 1] = (v >> k) & 1
    for page in inverted:
        if page >= 0:
            for row in range(page * 8, page * 8 + 8):
                image[row] = [1 - v for v in image[row]]
    return bytes(
        sum(image[y + k][x] << k for k in range(8))
        for y in range(0, 64, 8)
        for x in range(128)
    )


if __name__ == "__main__":
    for i in range(5):
        path = Path(f"golden/{i}.page")
        if sys.argv[1] == "--create":
            path.write_bytes(raster(i))
        assert path.read_bytes() == raster(i)
    if sys.argv[1] == "--create":
        sys.exit()
    prev = bytes(1024)
    seen = []
    for line in Path(sys.argv[1]).read_text().splitlines():
        *metadata, raw = line.split(",")
        i, k, r, dirty, completed, cursor, page = map(int, metadata)
        data = bytes.fromhex(raw)
        assert len(data) == 1024
        delta = [a ^ b for a, b in zip(prev, data)]
        assert sum(v.bit_count() for v in delta) <= 256
        assert sum(any(delta[j : j + 128]) for j in range(0, 1024, 128)) <= 1
        if r == 5:
            assert data == raster(i) and cursor == dirty == 0
            seen.append(i)
            print(i, k + 1, completed, hashlib.sha256(data).hexdigest())
        prev = data
    assert seen == [0, 1, 2, 3]
