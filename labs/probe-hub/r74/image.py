"""Audit the candidate UF2 entirely in memory using the existing updater's block checks."""

from pathlib import Path
import hashlib
import re
import sys
import tempfile

sys.path.insert(0, "host")
from link import Error, discover, choose
from update import validate_blocks, validate

image = Path("artifacts/zero/probe-hub-zero-four.uf2")
raw = image.read_bytes()
digest = hashlib.sha256(raw).hexdigest()
assert digest == Path(str(image) + ".sha256").read_text().strip()
data = validate_blocks(raw)
tags = re.findall(rb"PROBE-HUB4:RP2040-ZERO:(1\.1-four-[0-9a-f]{12})!", data)
assert len(tags) == 1
try:
    validate(raw)
except Error as e:
    assert "build marker" in str(e)
else:
    raise AssertionError("Installed probe updater accepted the spare image")

# Synthetic descriptors only. The installed three-port CLI must ignore the spare.
product = re.search(rb"Pico Debug Hub 4 \(CMSIS-DAP\)\x00", data).group()[:-1].decode()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    spare = root / "1-7"
    spare.mkdir()
    for name, value in dict(
        idVendor="2e8a",
        idProduct="000c",
        product=product,
        serial="1234123412341234",
        busnum="1",
        devnum="7",
    ).items():
        (spare / name).write_text(value)
    devices = discover(root)
    assert len(devices) == 1 and devices[0].kind == "unknown"
    try:
        choose(devices)
    except Error:
        pass
    else:
        raise AssertionError("Installed CLI selected the four-port spare")

print(tags[0].decode(), len(raw) // 512, "UF2 blocks", digest)
print("Old updater and old discovery reject the spare.")
