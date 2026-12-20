"""During the assigned audit, retain only the occupied sector ranges and digest."""

from pathlib import Path
from itertools import groupby
import hashlib
import json
import sys


def summary(data):
    digest = hashlib.sha256(data).hexdigest()
    if (
        digest != "01aea396b79d0cb863e56dc20926253553292731f00f8954017e980bd05a6c87"
        or len(data) != 356 * 4096
    ):
        raise ValueError("Unknown staging window")
    groups = groupby(
        range(356), lambda i: data[i * 4096 : (i + 1) * 4096] != b"\xff" * 4096
    )
    return dict(
        sha256=digest,
        nonblankInclusive=[
            [ids[0], ids[-1]]
            for occupied, group in groups
            if occupied
            for ids in [list(group)]
        ],
    )


if __name__ == "__main__":
    print(json.dumps(summary(Path(sys.argv[1]).read_bytes()), indent=2))
