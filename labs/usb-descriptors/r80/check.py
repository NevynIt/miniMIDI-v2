"""Offline R80 acceptance using two isolated Unix pseudo-terminals."""

import os
from pathlib import Path
import pty
import subprocess as sp
import sys
import tty

import serial

from upload import BASE, META, SECTOR, info, inspect_uf2, request, sha

build = Path("build/r80")
uf2 = Path("artifacts/miniMIDI-WeAct-Studio.uf2")
raw = uf2.read_bytes()
images = inspect_uf2(raw)
for i in [
    0,
    288,
    512 + 8,
    512 + 12,
    512 + 20,
    512 + 24,
    512 + 28,
    512 + 32,
    512 + 508,
    2 * META[1] + 40,
    2 * BASE[0] + 54,
    -342,
]:
    corrupt = bytearray(raw)
    corrupt[i] ^= 1
    try:
        inspect_uf2(corrupt)
    except ValueError:
        continue
    raise AssertionError(i)
for bad in [raw[:-512], raw + raw[-512:], raw[:-1]]:
    try:
        inspect_uf2(bad)
    except ValueError:
        continue
    raise AssertionError("incorrect length accepted")
print("UF2: 15 damaged container, selector, manifest and app cases refused")
flash = bytearray(b"\xff" * 0x400000)
flash[0x1F0000:0x200000] = bytes(range(256)) * 256
for p in range(0, len(raw), 512):
    a = int.from_bytes(raw[p + 12 : p + 16], "little") - 0x10000000
    assert 0 <= a < BASE[0] + len(images[0]) or BASE[1] <= a < BASE[1] + len(images[1])
    flash[a : a + 256] = raw[p + 32 : p + 288]
drive = None
for i, slot in enumerate("ab"):
    folder = build / slot
    volume = (folder / "mm_usb_drive/drive_image.img").read_bytes()
    if drive is not None:
        assert drive == volume
    drive = volume
    assert len(volume) == 1966080
    native = (folder / "mm_usb.bin").read_bytes()
    assert (
        native.ljust(len(images[i]), b"\xff")
        == images[i]
        == flash[BASE[i] : BASE[i] + len(images[i])]
    )
    for name in (
        "START.HTM",
        "SYNTH.HTM",
        "APC.HTM",
        "LUA.HTM",
        "SEQ.HTM",
        "PATCH.HTM",
        "AFTER.MMS",
        "SHOW.LUA",
        "HARMONY.DSP",
    ):
        data = (Path("build/studio") / name).read_bytes()
        assert data in native and data in volume, name
    nm = sp.check_output(["arm-none-eabi-nm", folder / "mm_usb.elf"], text=True)
    symbols = {
        cols[2]: int(cols[0], 16)
        for line in nm.splitlines()
        if len(cols := line.split()) == 3
    }
    assert symbols["weact_identity"] == 0x10000000 + BASE[i] + 0x200
    print(
        slot,
        "raw",
        len(native),
        "heap span",
        symbols["__StackLimit"] - symbols["__end__"],
        "FAT12 and embedded files match",
    )
initial = build / "factory.bin"
initial.write_bytes(flash)
sp.run([build / "sim", initial], check=True)
ports = [pty.openpty(), pty.openpty()]
for _, slave in ports:
    tty.setraw(slave)
masters = tuple(master for master, slave in ports)
paths = [os.ttyname(slave) for _, slave in ports]


def cli(channel, action):
    result = sp.run(
        [sys.executable, "r80/upload.py", "--port", paths[channel], action]
        + ([uf2] if action == "install" else []),
        capture_output=True,
        timeout=32,
        text=True,
    )
    assert result.returncode == 0, (action, result.stdout[-200:], result.stderr[-240:])
    print(("CDC", "UART")[channel], action, result.stdout.strip().splitlines()[-1])
    return result.stdout


try:
    for channel in (0, 1):
        # Prove actual replacement. The inbound image differs in every sector.
        offset = BASE[1 - channel]
        altered = flash.copy()
        for start in range(offset, offset + len(images[1 - channel]), SECTOR):
            altered[start + 513] ^= 0x40
        initial.write_bytes(altered)
        proc = sp.Popen([build / "sim", initial, *map(str, masters)], pass_fds=masters)
        try:
            assert "confirmed=1" in cli(channel, "status")
            with serial.Serial(paths[channel], 115200, timeout=2) as link:
                state = info(link)
                image = images[1 - channel]
                request(
                    link,
                    f"BEGIN {'BA'[channel]} {len(image)} {sha(image).hex()} {state['uid']}",
                )
                link.write(b"!R80 DATA 0 12345678 ffff\n")
                assert link.readline() == b"R80 ERR crc\n"
                with serial.Serial(paths[1 - channel], 115200, timeout=2) as rival:
                    rival.write(b"!R80 REBOOT\n")
                    assert rival.readline() == b"R80 ERR busy\n"
                link.write(b"!R80 DATA 0 truncated")
            assert "ABORTED" in cli(channel, "abort")
            assert "Confirmed" in cli(channel, "reboot")
            report = cli(channel, "install")
            assert f"slot {'BA'[channel]} generation {2+channel} " in report
            assert sha(image).hex() in report
            assert "R80 BOOTSEL" in cli(channel, "bootsel")
            assert proc.wait(timeout=4) == 0
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
        fresh = initial.read_bytes()
        i = 1 - channel
        assert fresh[BASE[i] : BASE[i] + len(image)] == image
        assert fresh[META[i] : META[i] + SECTOR] != flash[META[i] : META[i] + SECTOR]
        flash[META[i] : META[i] + SECTOR] = fresh[META[i] : META[i] + SECTOR]
        assert fresh == flash
finally:
    for pair in ports:
        for fd in pair:
            os.close(fd)
print(
    "A -> B -> A via two PTYs. Both full payloads, generation 3, selector and project sentinels intact."
)
