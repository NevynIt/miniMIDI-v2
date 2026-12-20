"""Produce a typed manifest from the checked-in, padded-at-load M33 fixture."""

import struct
from pathlib import Path

from pack import OUT, digest

data, directory = map(
    bytes.fromhex, Path("r35/results/demo.hex").read_text().splitlines()
)
abi, n = struct.unpack_from("<II", directory)
parts = list(struct.iter_unpack("<I8H", directory[8:188]))
assert len(directory) == 188 + 6 * n and abi == 0x350001
for check, start, size, *_ in parts:
    assert digest(data[start : start + size]) == check


def rows(items):
    return (
        "{"
        + ",".join("{" + ",".join(str(x) + "u" for x in row) + "}" for row in items)
        + "}"
    )


with (OUT / "web-card.inc").open("w") as f:
    print("constexpr uint8_t image[]={" + ",".join(map(str, data)) + "};", file=f)
    print(
        "constexpr Directory directory={",
        abi,
        ",",
        n,
        ",",
        rows(parts),
        ",",
        rows(struct.iter_unpack("<HHH", directory[188:])),
        "};",
        file=f,
    )
