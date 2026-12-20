"""One board only. Installation is pinned to the tested image and the preserved original."""

import hashlib
import os
import sys

import board as b


def original():
    raw = (b.PRIVATE / "original.bin").read_bytes()
    b.check(
        len(raw) == b.SIZE
        and hashlib.sha256(raw).hexdigest()
        == "21fa3716f048a5346bb4b8cabbbba549d6959a47b8e232d5ec1cac8a53c0933f",
        "backup mismatch",
    )
    return raw


def install():
    b.identify()
    b.check("there is no partition table" in b.pico("partition", "info"), "partitioned")
    old = original()
    b.check(
        b.read_flash(0, b.APP_BYTES) == old[: b.APP_BYTES], "unexpected application"
    )
    b.check(b.read_flash(b.SIZE - 4096, 4096) == old[-4096:], "last sector changed")
    path = b.PRIVATE / "installed.bin"
    data = (b.BUILD / "fm33.bin").read_bytes().ljust(b.APP_BYTES, b"\xff")
    b.check(
        len(data) == b.APP_BYTES and hashlib.sha256(data).hexdigest() == b.APP_SHA,
        "image mismatch",
    )
    with path.open("xb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    path.chmod(0o400)
    b.check(path.read_bytes() == data, "staging mismatch")
    b.identify()
    # picotool 2.1.1 uses 4096-byte erase units. No UF2 absolute workaround block.
    print(b.pico("load", "-v", path, "-o", "0x10000000")[-250:], flush=True)
    b.verify_app()


def readback():
    b.verify_app()
    old = original()
    h = hashlib.sha256()
    for pos in range(0, b.SIZE, 1024 * 1024):
        chunk = b.read_flash(pos, 1024 * 1024)
        h.update(chunk)
        offset = max(0, b.APP_BYTES - pos)
        b.check(
            chunk[offset:] == old[pos + offset : pos + len(chunk)],
            "outside app differs",
        )
        print(pos + len(chunk), "checked", flush=True)
    b.identify()
    print(
        "rest of flash identical",
        b.SIZE - b.APP_BYTES,
        "bytes, full digest",
        h.hexdigest(),
    )


if __name__ == "__main__":
    os.umask(0o077)
    with b.lock():
        b.guard()
        {"backup": b.backup, "install": install, "readback": readback}[sys.argv[1]]()
