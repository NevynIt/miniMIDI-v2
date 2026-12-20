"""Freeze a local R37 acquisition. The standard verification never rewrites it."""

from pathlib import Path
import gzip
import lzma
import re
import sys
import replay as r


def pack(take, session):
    build = r.HERE.parent / "build/r37"
    data = r.swap((build / "ref.bin").read_bytes())
    r.require(r.sha(data) == r.EXPECTED, "unexpected reference")
    logs = {b: (take / (b + ".bin")).read_bytes() for b in r.ROLES}
    tables = r.check(data, logs)
    planes = b"".join(data[i::32] for i in range(32))
    (r.DATA / "reference.planes.xz").write_bytes(lzma.compress(planes, preset=2))
    (r.DATA / "stats.json").write_bytes((take / "stats.json").read_bytes())
    for name, content in tables.items():
        if name == "trace.csv":
            content = gzip.compress(content, mtime=0)
            name += ".gz"
        (r.DATA / name).write_bytes(content)
    witnesses = b"".join((take / (b + ".frames")).read_bytes() for b in r.ROLES)
    (r.DATA / "witness.bin.gz").write_bytes(gzip.compress(witnesses, mtime=0))
    log = session.read_text()
    r.require(
        str(take.resolve()) in log and log.strip().endswith("probe released"),
        "unverified handback",
    )
    # Keep the UID-bearing SWD transcript in the private build tree.
    public = "\n".join(
        line
        for line in log.splitlines()
        if not re.search(
            r"(?:\b[a-fA-F0-9]{16}\b|slot=\d role|USB\(|Private trial|OK INFO|UID, SRAM|0x)",
            line,
        )
    )
    (r.DATA / "handback.txt").write_text(public + "\n")
    r.verify()


if __name__ == "__main__":
    pack(*map(Path, sys.argv[1:]))
