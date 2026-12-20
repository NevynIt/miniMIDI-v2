"""Split the SDK-linked ELF into a RAM trial and an unbootable XIP fragment."""

import hashlib
import struct
import subprocess
from pathlib import Path

out = Path("build-r16")
elf = out / "trial.elf"
base, top, extent = 0x20000000, 0x20082000, 8192
assert ".r16            0x10100000" in (out / "trial.elf.map").read_text()


def section(option, name):
    path = out / name
    subprocess.run(
        ["arm-none-eabi-objcopy", "-O", "binary", option, ".r16", elf, path], check=True
    )
    return path.read_bytes()


ram = section("-R", "trial.bin")
frag = section("-j", "fragment.bin")
sp, reset = struct.unpack_from("<II", ram)
assert sp == top and reset & 1 and base < reset < base + len(ram) < base + 384 * 1024
assert 4096 < len(frag) <= extent and struct.unpack_from("<I", frag)[0] != top
assert bytes.fromhex("d3deffff") not in frag
assert bytes.fromhex("d3deffff") in ram[:4096]
# Use only the RP2350 ARM-S RAM family, matching R33's measured RAM UF2.
count = (len(ram) + 255) // 256
with (out / "trial.uf2").open("wb") as file:
    for i in range(count):
        block = ram[i * 256 : i * 256 + 256].ljust(256, b"\0")
        file.write(
            struct.pack(
                "<8I256s220xI",
                0x0A324655,
                0x9E5D5157,
                0x2000,
                base + 256 * i,
                256,
                i,
                count,
                0xE48BFF59,
                block,
                0x0AB16F30,
            )
        )
(out / "scratch.bin").write_bytes(frag.ljust(extent, b"\xff"))
for name in ("trial.uf2", "trial.bin", "fragment.bin", "scratch.bin"):
    data = (out / name).read_bytes()
    print(name, len(data), hashlib.sha256(data).hexdigest())
