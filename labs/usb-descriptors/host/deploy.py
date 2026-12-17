#!/usr/bin/env python3
"""SWD recovery and picotool flashing specific to the authorized RP2040 lab bench."""

import argparse
import pathlib
import re
import struct
import subprocess
import tempfile
import time

TARGET = pathlib.Path("/sys/bus/usb/devices/3-1")
PROBE = pathlib.Path("/sys/bus/usb/devices/3-2")
PROBE_ID = "5044466888A8CC1C"
FLASH_ID = "5044187858B16B0C"


def read(path, item):
    try:
        return (path / item).read_text().strip()
    except OSError:
        return ""


def swd(command):
    if (read(PROBE, "serial"), read(PROBE, "idVendor"), read(PROBE, "idProduct")) != (
        PROBE_ID,
        "2e8a",
        "000c",
    ):
        raise SystemExit("Bench probe identity or port changed")
    result = subprocess.run(
        [
            "openocd",
            "-f",
            "interface/cmsis-dap.cfg",
            "-c",
            "adapter serial " + PROBE_ID,
            "-f",
            "target/rp2040.cfg",
            "-c",
            "adapter speed 5000; tcl_port disabled; telnet_port disabled; gdb_port disabled",
            "-c",
            "init; " + command + "; shutdown",
        ],
        check=False,
        capture_output=True,
        text=True,
    )
    if result.returncode or "Error:" in result.stderr:
        raise SystemExit(result.stderr)


def boot():
    return (read(TARGET, "idVendor"), read(TARGET, "idProduct")) == ("2e8a", "0003")


def wait(check):
    for _ in range(100):
        if check():
            return
        time.sleep(0.1)
    raise SystemExit("Target did not enumerate as expected")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", nargs="?", type=pathlib.Path)
    parser.add_argument("--reset", action="store_true")
    parser.add_argument(
        "--recover", action="store_true", help="Allow recovery of a target that does not enumerate"
    )
    args = parser.parse_args()
    if args.reset == bool(args.image):
        parser.error("Provide one UF2 image or --reset")
    if args.image and (not args.image.is_file() or args.image.suffix != ".uf2"):
        parser.error("Missing UF2 image")
    serial = read(TARGET, "serial").upper()
    if not boot() and serial != FLASH_ID and (serial or not args.recover):
        raise SystemExit("Target has changed or is absent")
    previous = read(TARGET, "devnum")
    if args.reset:
        # A per-core SYSRESETREQ can leave both cores spinning on the same
        # SIO lock. Follow the RP2040 SDK's watchdog_reboot(0, 0, 50)
        # sequence via SWD. Reset all domains except ROSC/XOSC. Allow 50 ms
        # for the debug port to acknowledge the last write (2 ticks per us).
        swd(
            "mww 0x40058000 0; mww 0x4005801c 0; "
            "mww 0x40010008 0x1fffc; mww 0x40058004 100000; mww 0x40058000 0x40000000"
        )
    else:
        if not boot():
            # Read the target's ROM table. UB is rom_reset_usb_boot, r1=1 suppresses MSC.
            with tempfile.TemporaryDirectory() as tmp:
                rom = pathlib.Path(tmp) / "table.bin"
                swd(f"halt; dump_image {rom} 0 0x200; resume")
                data = rom.read_bytes()
                offset = struct.unpack_from("<H", data, 0x14)[0]
                table = {k: v for k, v in struct.iter_unpack("<2sH", data[offset : offset + 128])}
                if data[16:19] != b"Mu\x01" or not 1 <= table.get(b"UB", 0) < 0x4000:
                    raise SystemExit("Unexpected RP2040 ROM")
                swd(f"reset halt; reg r0 0; reg r1 1; resume {table[b'UB'] & ~1:#x}")
        wait(boot)
        select = ["--bus", read(TARGET, "busnum"), "--address", read(TARGET, "devnum")]
        time.sleep(0.4)
        info = subprocess.check_output(["picotool", "info", "-a", *select], text=True)
        if "RP2040" not in info or not re.search(r"flash id:\s+0x" + FLASH_ID, info, re.IGNORECASE):
            raise SystemExit("Unexpected target flash ID")
        result = subprocess.run(
            ["picotool", "load", "-v", "-x", str(args.image), *select],
            check=False,
            capture_output=True,
        )
        if result.returncode:
            raise SystemExit(result.stdout + result.stderr)
    time.sleep(0.8)
    wait(lambda: read(TARGET, "serial").upper() == FLASH_ID and read(TARGET, "devnum") != previous)
    print(read(TARGET, "product"), read(TARGET, "serial"), "on", TARGET.name)


if __name__ == "__main__":
    main()
