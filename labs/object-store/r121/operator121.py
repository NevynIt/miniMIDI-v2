"""Directed test client for an assigned operator with R121 already in SRAM.
No firmware loading. R102 supplies the path, locks, current STOP and bridge.
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import types

from copy121 import exercise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("audit", type=Path)
    parser.add_argument("profile", choices=["sim", "curated"])
    parser.add_argument("result", type=Path)
    parser.add_argument("--browser", type=Path, help="R115.zip for second take on sim")
    args = parser.parse_args()
    if not __debug__ or not os.environ.get("R121_CLAIM"):
        parser.error("Use normal Python with an active R121_CLAIM")
    if args.browser and args.profile != "sim":
        parser.error("Full browser delivery requires sim")
    sys.path.insert(0, str(args.audit / "labs/usb-descriptors/r102"))
    import rig
    from alpha import wait_path

    rig.guard()
    status = subprocess.check_output([sys.executable, rig.rounds, "status"], text=True)
    assert f"Active R121 by object-store ({os.environ['R121_CLAIM']})" in status.splitlines()
    rig.panel()
    for path in ("3-1", "5-1", "7-1"):
        assert rig.attr(path, "power/runtime_status") == "active"

    def ident(product):
        wait_path("2e8a", "0009")
        rig.match("5-1", rig.alpha, "2e8a", "0009")
        assert rig.attr("5-1", "product") == "miniMIDI " + product

    ident("R121")
    tty, = rig.devices.glob("5-1:*/tty/ttyACM*")
    port = Path("/dev/lab-serial") / tty.name
    assert port.is_char_device()
    assert port.stat().st_rdev == os.makedev(*map(int, (tty / "dev").read_text().split(":")))
    args.result.mkdir(mode=0o700)
    controls = types.SimpleNamespace(ident=ident, guard=rig.guard, ask=rig.ask,
                                     expect=rig.expect, pause=rig.pause, bravo_port=rig.bravo_port)
    with rig.serial.Serial(str(port), 115200, timeout=3, write_timeout=.3, exclusive=True) as p:
        ident("R121")
        rig.pause(.12)
        p.reset_input_buffer()
        rig.expect(rig.ask(p, "id"), uid=rig.alpha, build="R121", mhz=144, audio_oe=0, sd_oe=0)
        try:
            exercise(controls, p, args.audit, args.profile == "sim",
                     args.result, "5 38", args.browser)
        finally:
            p.write(b"reboot\n")


if __name__ == "__main__":
    main()
