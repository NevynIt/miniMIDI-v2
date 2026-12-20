"""Attended operations for R16 only. The default CLI is offline."""

import hashlib
import os
import subprocess
import sys
import tempfile
import time
from pathlib import Path

LAB = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(LAB / "r33"))
import board as b
import measure

BUILD = LAB / "build-r16"
SIZE = 8192
OFFSET = 0x100000
BLANK = bytes([255]) * SIZE
RAM = "b031959a60826b2389781e8d07a492c5707a1b6fe4c6ff0f65c4035770def451"
FLASH = "47d3d7f57e7bc5c227505e24e0907e1cda9b2c03e3d11c58c0a59eb81f81a990"
WHOLE = "c719f599c19b0cbd44eb1d898e002b80e5500707d358578f0beca689af0585b7"


def authorize():
    # Historical operator record. Fail closed once this assignment has ended.
    b.check(__debug__ and os.environ.get("R16_SLOT") == "f6b702cd8abc", "unassigned")
    helper = "/workspace/miniMIDI-v2/labs/orchestration/rounds/rounds.py"
    lines = subprocess.check_output(
        ["python3", helper, "status"], text=True
    ).splitlines()
    b.check("Active R16 by dsp-vm (f6b702cd8abc)" in lines, "R16 closed")
    b.guard()


def local():
    b.BUILD = BUILD
    b.RAM_SHA = {"trial": RAM}
    b.verify_ram("trial")
    image = (BUILD / "scratch.bin").read_bytes()
    b.check(
        len(image) == SIZE and hashlib.sha256(image).hexdigest() == FLASH,
        "XIP fragment digest",
    )
    b.check(bytes.fromhex("d3deffff") not in image, "unexpected image definition")
    return image


def current():
    b.verify_app()
    return b.read_flash(OFFSET, SIZE)


def confirmed(port, name="r16"):
    msg = b.info(port, name)
    b.check("hz=150000000 " in msg and "confirmed=1" in msg, "not idle/confirmed")


def enter_rom(name):
    with b.connect() as port:
        confirmed(port, name)
        b.to_rom(port)


def check_full():
    b.check(current() == BLANK, "scratch is not empty")
    h = hashlib.sha256()
    for pos in range(0, b.SIZE, 1024 * 1024):
        h.update(b.read_flash(pos, 1024 * 1024))
        print("checked", pos + 1024 * 1024, flush=True)
    b.check(h.hexdigest() == WHOLE, "unexpected flash contents")
    print("full R33 image verified", h.hexdigest(), flush=True)


def pilot():
    # Prove remote entry both on command and without any host confirmation.
    enter_rom("fm33")
    b.check(current() == BLANK, "unexpected scratch contents")
    b.ram("trial")
    with b.connect() as port:
        b.info(port, "r16")
        b.to_rom(port)
    a, start = b.ram("trial")
    b.wait_usb(a, b.ROM)
    print("unopened fallback", round(time.monotonic() - start, 3), flush=True)
    b.check(current() == BLANK, "unexpected scratch contents")


def ram():
    b.check(current() == BLANK, "scratch not blank")
    b.ram("trial")
    with b.connect() as port:
        measure.keep(port, "r16")
        b.check(
            b.request(port, "CASE 1100") == "R16 locked", "unexpected XIP in RAM trial"
        )


def scratch(install, fragment):
    # The only writes in this study. Each is a full pair of blank-checked sectors.
    before, after = (BLANK, fragment) if install else (fragment, BLANK)
    b.check(
        OFFSET >= b.APP_BYTES
        and OFFSET + SIZE < b.SIZE - 4096
        and OFFSET % 4096 == 0
        and SIZE == 8192,
        "span",
    )
    b.check(current() == before, "unrecognized starting contents")
    with tempfile.TemporaryDirectory(dir=b.PRIVATE) as folder:
        path = Path(folder) / "span.bin"
        path.write_bytes(after)
        b.check(path.read_bytes() == after, "staging error")
        b.identify()
        print(
            b.pico("load", "-v", path, "-o", hex(0x10000000 + OFFSET))[-90:], flush=True
        )
    b.check(current() == after, "scratch readback mismatch")
    print("scratch verified", hashlib.sha256(after).hexdigest(), flush=True)


def arm(fragment):
    b.check(current() == fragment, "XIP bytes")
    b.ram("trial")
    with b.connect() as port:
        measure.keep(port, "r16")
        h = 2166136261
        for x in fragment:
            h = ((h ^ x) * 16777619) & 0xFFFFFFFF
        b.check(b.request(port, f"CASE X{h:08x}") == "R16 verified", "XIP proof")
        confirmed(port)


def finish():
    check_full()
    b.resume()
    enter_rom("fm33")
    b.resume()
    time.sleep(11)
    with b.connect() as port:
        confirmed(port, "fm33")
    b.route(b.CDC)
    print("R33 confirmed. Serial closed.", flush=True)


if __name__ == "__main__":
    os.umask(0o077)
    fragment = local()
    if len(sys.argv) == 1:
        print("offline image pins OK")
    else:
        # Exact invocation in the recorded slot only. Future trials require reassignment.
        authorize()
        with b.lock():
            b.guard()
            commands = {
                "pilot": pilot,
                "ram": ram,
                "rom": lambda: enter_rom("r16"),
                "check": check_full,
                "stage": lambda: scratch(True, fragment),
                "arm": lambda: arm(fragment),
                "clean": lambda: scratch(False, fragment),
                "finish": finish,
            }
            commands[sys.argv[1]]()
