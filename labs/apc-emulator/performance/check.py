"""Offline release checks. No USB enumeration, boot or flash commands."""
from pathlib import Path
import hashlib
import re
import struct
import subprocess

out = Path("build/live")
web = (out / "APC-Live.html").read_bytes()
assert web == Path("web/live/APC-Live.html").read_bytes()
assert b"<script defer src=" not in web and b"stylesheet" not in web
drive = (out / "drive_image.img").read_bytes()
assert b"START   HTM" in drive and web in drive
for board, family in {"weact_r80": 0xE48BFF59, "pico2": 0xE48BFF59, "pico": 0xE48BFF56}.items():
    firmware = Path(f"artifacts/APC-Live-{board}.uf2").read_bytes()
    base = out / board / "apc_live"
    binary = base.with_suffix(".bin").read_bytes()
    assert len(firmware) % 512 == 0 and web in binary
    blocks = []
    for pos in range(0, len(firmware), 512):
        a,b,flags,address,length,index,count,chip = struct.unpack_from("<8I",firmware,pos)
        assert (a,b) == (0x0A324655,0x9E5D5157)
        assert struct.unpack_from("<I",firmware,pos+508)[0] == 0x0AB16F30
        assert length == 256 and flags & 0x2000
        if chip == 0xE48BFF57:  # RP2350 compatibility header
            assert pos == 0 and board != "pico" and address == 0x10ffff00
            continue
        assert chip == family and index == len(blocks)
        assert address == 0x10000000 + index * 256
        assert count == (len(binary)+255)//256
        blocks.append(firmware[pos+32:pos+288])
    assert b"".join(blocks)[:len(binary)] == binary
    symbols = subprocess.check_output(["arm-none-eabi-nm","-S",base.with_suffix(".elf")],text=True)
    loc = int(re.search(r"^([0-9a-f]+) 00008000 r .*storageE$",symbols,re.M)[1],16)
    assert loc % 4096 == 0 and 0x10000000 < loc <= 0x10000000 + len(binary)-32768
    assert (b"LINE ON" in binary) == (board == "weact_r80")
    for marker in (b"BOOTSEL",b"PANIC",b"miniMIDI APC"):
        assert marker in binary, marker
    used = int(re.search(r"^([0-9a-f]+) . __bss_end__$",symbols,re.M)[1],16)-0x20000000
    print(board, "flash",len(binary),"static RAM",used,"bytes",hashlib.sha256(firmware).hexdigest())
