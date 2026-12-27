"""Independently compare the browser download to the original archive."""
from hashlib import sha256
from pathlib import Path
from sys import argv
from zipfile import ZipFile

mode, download = argv[1:]
suffix, offset, before = {
    "Tracks": ("/Sessions/00_Bristol.ncs", 747, 67),
    "Rhythm": ("/Sessions/00_DN 1.ncs", 743, 96),
}[mode]
original = Path("/tmp/minimidi-circuit") / (mode + ".zip")
changed = []
with ZipFile(original) as a, ZipFile(download) as b:
    assert sorted(a.namelist()) == sorted(b.namelist())
    for name in a.namelist():
        raw, out = a.read(name), b.read(name)
        if raw == out:
            continue
        assert name.endswith(suffix)
        assert raw[offset] == before
        assert out == raw[:offset] + bytes([43]) + raw[offset+1:]
        changed.append(name)
        print(name, len(raw), sha256(raw).hexdigest(), sha256(out).hexdigest())
    assert len(changed) == 1
    print(mode, len(a.namelist()), "members verified. One byte at", offset, before, "-> 43")
