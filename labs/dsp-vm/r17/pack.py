"""Convert *these builds* to one page per module. No dynamic ELF parser on Pico."""

import csv
import hashlib
import re
import struct
import subprocess
from pathlib import Path

out = Path("build-r17")
hw = 0x2007D000
names = ["glass", "wire", "mist", "wrong", "hard", "stall"]
pages, rows = [], []
for number, name in enumerate(names):
    f = out / "modules" / name
    raw = f.with_suffix(".bin").read_bytes()
    elf = f.with_suffix(".elf")
    info = f.with_suffix(".audit").read_text()
    dis = f.with_suffix(".dis").read_text()
    assert not subprocess.check_output(["arm-none-eabi-nm", "-u", elf])
    symbols = subprocess.check_output(["arm-none-eabi-nm", elf], text=True)
    data = int(re.search(r"^(\w+) T samples$", symbols, re.MULTILINE)[1], 16) - hw
    assert "ELF32" in info and "little endian" in info and "Version5 EABI" in info
    assert "Machine:                           ARM" in info
    assert int(re.search("Entry point address: +([0-9a-fx]+)", info)[1], 16) == hw + 1
    assert "Tag_THUMB_ISA_use:" in info
    isa = 33 if "Tag_CPU_arch: v8-M.mainline" in info else 6
    abi = 2 if "hard-float ABI" in info else 1
    assert (isa == 6) == (name == "wrong") and (abi == 2) == (name == "hard")
    if isa == 33:
        assert "Tag_DSP_extension: Allowed" in info and "Tag_FP_arch: FPv5" in info
    imports = int(name in ("wire", "mist"))
    assert len(re.findall(r"\bblx?\s+", dis)) == imports and "__aeabi_" not in dis
    relocs = re.findall(r"^(\w+)\s+\w+ (R_ARM_\w+)\s+\w+\s+(\S+)", info, re.MULTILINE)
    assert len(relocs) == info.count("R_ARM_") == int(name != "stall")
    fix = 0
    kind = "none"
    if relocs:
        off, kind, section = relocs[0]
        fix = int(off, 16) - hw
        assert section == ".voice" and 0 < fix <= data - 4 and not fix % 4
        assert kind == ("R_ARM_REL32" if name == "mist" else "R_ARM_ABS32")
        if kind == "R_ARM_ABS32":
            assert struct.unpack_from("<I", raw, fix)[0] == hw + data
    assert len(raw) - data == (0 if name == "stall" else 1024)
    mode = {"glass": 0, "wire": 1, "mist": 2}.get(name, 0)
    # board, ISA, calling convention, context, host and required helper bits are explicit.
    body = struct.pack(
        "<15I",
        0x3149564E,
        1,
        2350 if isa == 33 else 2040,
        isa,
        abi,
        1,
        1,
        imports,
        number,
        hw,
        mode,
        len(raw),
        data,
        fix,
        1,
    )
    h = 2166136261
    for v in body + raw:
        h = ((h ^ v) * 16777619) & 0xFFFFFFFF
    page = (body + struct.pack("<I", h) + raw).ljust(2048, b"\0")
    assert len(page) == 2048
    pages.append(page)
    rows.append(
        [
            name,
            isa,
            abi,
            len(raw),
            data,
            len(raw) - data,
            kind,
            hex(fix),
            imports,
            hashlib.sha256(page).hexdigest(),
        ]
    )
    print(*rows[-1][:-1])
# Disposable block image. The test target and the browser build carry only the approved pages.
(out / "simulated.sd").write_bytes(b"".join(pages))
with (out / "results/modules.csv").open("w") as f:
    w = csv.writer(f, lineterminator="\n")
    w.writerow(
        [
            "file",
            "isa",
            "abi",
            "bytes",
            "code",
            "table",
            "relocation",
            "offset",
            "helperCalls",
            "pageSha256",
        ]
    )
    w.writerows(rows)
with (out / "card.inc").open("w") as f:
    for name, page in zip(names, pages):
        if name == "stall":
            print("#ifdef R17_RECOVERY_TRIAL", file=f)
        print("{ //", name, file=f)
        for offset in range(0, len(page.rstrip(b"\0")), 24):
            print(",".join(map(str, page[offset : offset + 24])) + ",", file=f)
        print("},", file=f)
        if name == "stall":
            print("#endif", file=f)
with (out / "pins.inc").open("w") as f:
    for page in pages:
        print("{" + ",".join(map(str, hashlib.sha256(page).digest())) + "},", file=f)
