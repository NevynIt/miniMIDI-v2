"""Read the selected bench Pico's demo disk via MSC and verify its FAT12 contents."""

import struct
import subprocess
import sys
from pathlib import Path


def read_pico(size):
    import usb.core
    import usb.util

    dev = usb.core.find(idVendor=0xCAFE, idProduct=0x4052, serial_number="5044187858B16B0C")
    assert dev.bus == 3 and dev.port_numbers == (1,)
    assert dev.get_active_configuration()[7, 0].bInterfaceClass == 8
    data = bytearray()
    active = dev.is_kernel_driver_active(7)
    if active:
        dev.detach_kernel_driver(7)
    try:
        usb.util.claim_interface(dev, 7)
        for i in range(0, size // 512, 16):
            cmd = struct.pack(">BBIBHB", 0x28, 0, i, 0, 16, 0)
            dev.write(6, struct.pack("<4sIIBBB16s", b"USBC", i, 8192, 128, 0, 10, cmd))
            data.extend(dev.read(0x86, 8192, 3000))
            assert bytes(dev.read(0x86, 13)) == struct.pack("<4sIIB", b"USBS", i, 0, 0)
    finally:
        usb.util.release_interface(dev, 7)
        if active:
            dev.attach_kernel_driver(7)
    return bytes(data)


if __name__ == "__main__":
    demo = "studio" if "--studio" in sys.argv else "ensemble"
    path = Path(f"build/{demo}-pico/mm_usb_drive/drive_image.img")
    if "--bench" in sys.argv:
        from os import path as osp

        sys.path.insert(0, osp.abspath("host"))
        from console import Console

        with Console() as c:
            status = c.send("status")
            assert "images" in status and not status["streams"] and not status["engine"][0]
            assert c.board["serial"] == "5044187858B16B0C" and c.board["port"] == "3-1"
            image = read_pico(path.stat().st_size)
        assert image == path.read_bytes()
        path = Path(f"build/{demo}-readback.img")
        path.write_bytes(image)
    site = Path(f"build/{demo}-site")
    subprocess.run([sys.executable, "pico-drive/check.py", path, site], check=True)
    for name in (
        "START.HTM",
        "SYNTH.HTM",
        "SEQ.HTM",
        "PATCH.HTM",
        "LUA.HTM",
        "AFTER.MMS" if demo == "studio" else "BUILD.JS",
        "APC.HTM",
    ):
        if demo == "studio" and name.endswith(".HTM") and name not in ("APC.HTM", "START.HTM"):
            assert "START.HTM#" in (site / name).read_text()
        else:
            assert (site / name).stat().st_size > 1000
