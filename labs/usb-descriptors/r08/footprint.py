"""Verify the offline ARM builds, without opening a device."""
from pathlib import Path
import struct
import subprocess

drive = Path("build/studio-pico/mm_usb_drive/drive_image.img").read_bytes()
assert drive == Path("build/studio-pico2/mm_usb_drive/drive_image.img").read_bytes()
assert len(drive) == 3840 * 512
print("Matching FAT12 volumes", len(drive), "bytes")
for board, family in (("pico", 0xE48BFF56), ("pico2", 0xE48BFF59)):
    path = Path("build/studio-" + board)
    uf2 = Path(f"artifacts/miniMIDI-studio-{board}.uf2").read_bytes()
    binary = (path/"mm_usb.bin").read_bytes()
    payload = bytearray()
    for pos in range(0, len(uf2), 512):
        magic, magic2, flags, address, size, index, blocks, chip = struct.unpack_from("<8I", uf2, pos)
        assert magic == 0x0A324655 and magic2 == 0x9E5D5157 and size == 256
        if chip == 0xE48BFF57:  # RP2350 compatibility block, outside the ARM application
            assert board == "pico2" and pos == 0 and flags == 0xA000
            continue
        assert chip == family and flags == 0x2000 and index * size == len(payload)
        assert address == 0x10000000 + len(payload)
        payload += uf2[pos+32:pos+32+size]
    assert payload[:len(binary)] == binary and len(payload) == blocks * 256 <= 0x1F0000
    for name in ("START.HTM", "AFTER.MMS", "SHOW.LUA"):
        source = (Path("build/studio") / name).read_bytes()
        assert source in binary and source in drive
    symbols = subprocess.check_output(
        ["arm-none-eabi-nm", "-S", "-C", path/"mm_usb.elf"], text=True
    ).splitlines()

    def locate(name):
        line, = [l.split() for l in symbols if l.endswith(" " + name)]
        return int(line[0], 16)

    gap = locate("__StackLimit") - locate("__end__")
    assert 0x10000000 <= locate("studio::scorebook::scores") < 0x101F0000
    print(board, "binary", len(binary), "padded", len(payload), "before boot banks", 0x1F0000-len(payload),
          "pre-allocation heap span", gap)
