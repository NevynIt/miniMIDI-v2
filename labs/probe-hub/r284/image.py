from pathlib import Path
import sys, struct, subprocess, json

sys.path.insert(0, "/mnt/data/Firmware/R271")
from profile import verify, payload

B = 0x2007F000


def make():
    verify()
    data, sym, m = payload(2)
    ref = json.load(open("/mnt/data/Firmware/R271/profile.json"))["targets"][
        "cortex-m33"
    ]
    assert ref["sha256"] == m["sha256"] and m["case"] == 20
    assert [
        sym[k] - B for k in ("blocks213", "state", "port234", "table", "A", "B")
    ] == [348, 380, 353, 776, 520, 648]
    prog = Path("build/load.bin").read_bytes()
    assert len(prog) <= 1072
    sy = {
        row[2]: int(row[0], 16)
        for line in subprocess.check_output(
            ["arm-none-eabi-nm", "build/load.elf"], text=True
        ).splitlines()
        if len(row := line.split()) == 3
    }
    blob = bytearray(data)
    struct.pack_into("<III", blob, 380, 0, 0, 0)
    blob[784:1856] = prog.ljust(1072, b"\0")
    struct.pack_into(
        "<64I",
        blob,
        3072,
        B + 4096,
        *[sy["irq"] + 1 if i == 26 else sy["finish"] + 1 for i in range(1, 64)],
    )
    return blob, sy, sym


blob, sy, sym = make()
assert (
    sym["A"] + 128 == sym["B"]
    and sym["B"] + 128 == sym["table"]
    and sym["table"] + 4 <= sy["finish"]
)
Path("build/payload.bin").write_bytes(blob)
