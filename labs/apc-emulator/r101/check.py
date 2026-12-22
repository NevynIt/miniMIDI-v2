"""Offline R101, R105 and R135 checks. No discovery, flashing or board communication."""
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import sys

out = Path("build/r101")
for profile in sys.argv[1:] or ["safe"]:
    library = {"r135": "arm", "r135-raw": "direct"}.get(profile)
    installed = profile == "r105"
    if library:
        base = Path("build/r135") / library / "apc_live"
        marker_build = b"APC Live R135-raw" if library == "direct" else b"APC Live R135-mmi"
    else:
        base = (Path("build/r105/ram") if installed else out / profile) / "apc_live"
        marker_build = b"APC Live R105" if installed else b"APC Live R101"
    binary = base.with_suffix(".bin").read_bytes()
    firmware = base.with_suffix(".uf2").read_bytes()
    elf = base.with_suffix(".elf")
    symbols = subprocess.check_output(["arm-none-eabi-nm", "-C", elf], text=True)
    asm = subprocess.check_output(["arm-none-eabi-objdump", "-Cd", elf], text=True)
    main = asm.split("<main>:\n")[1].split("\n\n")[0]
    for name in ("watchdog_enable_caused_reboot", "watchdog_enable", "watchdog_update",
                 "rom_reset_usb_boot", "multicore_launch_core1_with_stack"):
        assert f"<{name}>" in main, name
    for marker in (b"PANIC", b"BOOTSEL", b"REBOOT", b"PORTS", b"SHOW", marker_build,
                   Path("r101/r99/BANK.BIN").read_bytes(), Path("build/live/APC-Live.html").read_bytes()):
        assert marker in binary
    assert b"LINE ON" not in binary
    enabled = (0, 0) if library else {"safe": (0, 0), "r105": (0, 0), "link-speaker": (0, 1),
               "link-host": (1, 0), "link-both": (1, 1)}[profile]
    ninja = (base.parent / "build.ninja").read_text()
    for flag, value in zip(("HOST", "SPEAKER"), enabled):
        assert f"-DR101_{flag}={value}" in ninja
    assert ("r97::WeAct" in symbols) == bool(enabled[1])
    if not enabled[0]:
        assert "tuh_configure" not in symbols
        assert main.count("<tusb_rhport_init>") == 1
    if installed or library:
        assert "-DAPC_R105=1" in ninja
        assert "i2c_init" in symbols and b"HALO ON" in binary
        for symbol in ("pio_usb", "tuh_", "spi_init", "r97_mono_program",
                       "gpio_set_dir", "halo::compose", "line::enable"):
            assert symbol not in symbols, symbol
        if installed:
            assert firmware == Path("artifacts/APC-Live-R105-weact_r80.uf2").read_bytes()
            assert hashlib.sha256(firmware).hexdigest() == "d36c614cc7a43cdfb33454f2ccfc689615622f42d2247d18ee897e6e2878f2a7"
        if library:
            assert b"LIBRARY" in binary and b"fixture=1" in binary
            assert "-DAPC_R135=1" in ninja and "r113::Screen::poll<r113::PicoBus>" in symbols
            assert ("-DAPC_DIRECT_READER=1" in ninja) == (library == "direct")
            for name in ("atlasSource", "original0", "original11"):
                assert re.search(r"^10[0-9a-f]{6} . r135::fixture::" + name + "$", symbols, re.M)
            assert ("r135::fixture::nightMMI" in symbols) == (library == "arm")
            assert Path("build/r135/Night Atlas.sf2").read_bytes() in binary
        for name, digest in (("bus", "fd9c234cd072296bf8a7957f229988453e9b9c4f6be15f55d9587d6f9b9a76ff"),
                             ("halo", "441bcbf792767ce1d5914b8fe90eedf09447a365245e827aa9280f184e39c535")):
            assert hashlib.sha256(Path(f"r105/r104/{name}.hpp").read_bytes()).hexdigest() == digest
    assert not len(firmware) % 512
    data = bytearray()
    for pos in range(0, len(firmware), 512):
        a,b,flags,address,length,index,count,chip = struct.unpack_from("<8I", firmware, pos)
        assert (a,b) == (0x0A324655,0x9E5D5157)
        assert struct.unpack_from("<I", firmware, pos + 508)[0] == 0x0AB16F30
        assert length == 256 and flags & 0x2000
        if chip == 0xE48BFF57:  # RP2350 compatibility header
            assert pos == 0 and address == 0x10ffff00
            continue
        assert chip == 0xE48BFF59 and index * 256 == len(data)
        assert address == 0x10000000 + len(data)
        assert count == (len(binary)+255)//256
        data.extend(firmware[pos+32:pos+288])
    assert data[:len(binary)] == binary
    def symbol(name):
        return int(re.search("^([0-9a-f]+) . " + name + "$", symbols, re.M)[1], 16)
    end = symbol("__bss_end__")
    gap = symbol("__HeapLimit") - end
    assert gap > (24576 if library else 65536) and len(binary) < 16 * 1024 * 1024
    print(profile, "flash", len(binary), "static SRAM", end-0x20000000, "gap", gap,
          "sha256", hashlib.sha256(firmware).hexdigest())
