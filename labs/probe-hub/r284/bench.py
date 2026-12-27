"""Only for the live R284 reservation on the verified R9 rig."""

import sys, subprocess, json, hashlib, time
from pathlib import Path

F = Path("/mnt/data/Firmware")
sys.path.insert(0, str(F / "R275"))
import routes
from routes import r


def guard():
    status = subprocess.check_output(
        ["python3", r.R / "rounds.py", "status"], text=True
    ).splitlines()
    if (
        not __debug__
        or (r.R / "FIRMWARE-STOP").exists()
        or "Active R284 by probe-hub (33177a00699f)" not in status
    ):
        raise RuntimeError("No R284 reservation")
    for slot, (path, uid, _) in r.routes.items():
        assert r.attr(r.SYS / path, "serial") == uid
        profile = json.loads((F / "R271/profile.json").read_text())["targets"][
            "cortex-m33" if slot == 2 else "cortex-m0plus"
        ]
        assert (
            hashlib.sha256((F / f"R271/p{slot}.json").read_bytes()).hexdigest()
            == profile["traceSha256"]
        )
    assert r.attr(r.SYS / "7-1", "serial") == r.SN


r.guard = routes.guard = guard
if __name__ == "__main__":
    guard()
    routes.consoles()
    for slot in (2, 4):
        with r.route(slot) as p:
            assert p.mem(0xE000ED08) == 0x20000000
            if slot == 2:
                for i in [
                    0x2007BCD0,
                    0x40050000,
                    0x40050008,
                    0x4005000C,
                    0x4001003C,
                    0x40010040,
                    0x40010044,
                    0xE000E100,
                    0xE000E104,
                    0x50110040,
                    0x5011004C,
                    0x50110074,
                    0x50110078,
                    0x50110090,
                ]:
                    print(hex(i), hex(p.mem(i)))
                for pin in (10, 11, 12, 13, 16, 17, 18, 19, 20, 21):
                    print(
                        pin,
                        hex(p.mem(0x40028000 + 8 * pin)),
                        hex(p.mem(0x40028004 + 8 * pin)),
                    )


def preflight(p):
    elf = Path("/workspace/labs/apc-emulator/labs/apc-emulator/build/r110/alpha.elf")
    symbols = subprocess.check_output(["arm-none-eabi-nm", "-S", elf], text=True)
    assert "2001cf38 00026948 B _ZN6travel6playerE" in symbols
    data = subprocess.check_output(
        ["arm-none-eabi-objcopy", "-O", "binary", "-j", ".data", elf, "/dev/stdout"]
    )
    for a in (0x20000378, 0x20000EA4, 0x20009434, 0x2000FD04):
        block = b"".join(r.word(p.mem(a + i)) for i in range(0, 32, 4))
        print(hex(a), block == data[a - 0x20000110 : a - 0x20000110 + 32])
        assert block == data[a - 0x20000110 : a - 0x20000110 + 32]
    print(
        "mode",
        p.mem(0x2001A9F4),
        "dma",
        hex(p.mem(0x50000400)),
        "reset",
        hex(p.mem(0x40020000)),
    )
    assert not p.mem(0xE000ED94) & 1
    assert [p.mem(0x50110000 + i) for i in (0x40, 0x4C, 0x74, 0x78, 0x90)] == [
        1,
        0x20010000,
        9,
        12,
        0x1D010,
    ]
    assert all(
        p.mem(0x40028004 + 8 * i) == 31 for i in (10, 11, 12, 13, 18, 19, 20, 21)
    )
    assert p.mem(0x2007BCD0) == 0 and p.mem(0x2001A9F4) == 0
    assert [
        p.mem(i)
        for i in (
            0x40050000,
            0x40050008,
            0x4005000C,
            0x4001003C,
            0x40010040,
            0x40010044,
        )
    ] == [0x80000001, 120, 0x52000, 1, 65536, 2]
    assert (
        p.mem(0xE000E100) == 0x4008
        and p.mem(0xE000E104) == 0
        and p.mem(0xE000ED08) == 0x20000000
    )
    assert not p.mem(0xE000E010) & 7
