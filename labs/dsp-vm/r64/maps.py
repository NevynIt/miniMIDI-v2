"""Count linked spans in bytes, including SDK copy-down and alignment."""
import csv
import subprocess
from pathlib import Path

b = Path("build-r64")
out = b / "results"
modes = ["stock", "duo", "next", "compact", "shared"]


def symbols(listing):
    result = {}
    for line in listing.splitlines():
        bits = line.split()
        if len(bits) >= 3:
            result[bits[-1]] = (int(bits[0], 16), int(bits[1], 16) if len(bits) == 4 else 0)
    return result


with (out / "arm.csv").open("w") as f, (out / "objects.csv").open("w") as g:
    sizes = csv.writer(g, lineterminator="\n")
    arm = csv.writer(f, lineterminator="\n")
    arm.writerow("board variant flash deltaFlash staticSRAM deltaSRAM data bss heapCeiling newWave".split())
    for board, flags in [
        ("pico2", ["-mcpu=cortex-m33", "-march=armv8-m.main+fp+dsp", "-mfloat-abi=softfp", "-mcmse"]),
        ("pico", ["-mcpu=cortex-m0plus"]),
    ]:
        obj = b / (board + "-sizes.o")
        subprocess.run(
            ["bash", "-ec", 'source r64/flags.sh; arm-none-eabi-g++ -mthumb -Os -c "${flags[@]}" "$@"',
             "sizes", *flags, "r64/sizes.cpp", "-o", obj],
            check=True,
        )
        layout = symbols(subprocess.check_output(["arm-none-eabi-nm","-S",obj],text=True))
        items = {k[:-6]: v for k, (_,v) in layout.items() if k.endswith("_bytes")}
        assert items["vm"] + items["voice"] + items["part"] + items["sample"] == 1680
        assert items["keys"] - 8 * items["slot"] == 268
        # Same live allocation model checked by the host counter in test.cpp.
        shared = (items["program"] + 16 + items["instrument"] + 48 * items["held"]
                  + 32 * 4 + 48 * 2 + 4 * items["label"] + 24 * 8 + 3 * 4 + 71)
        assert shared == 8979
        if board == "pico2":
            sizes.writerow(["board", *items])
        sizes.writerow([board, *items.values()])
        for mode in modes:
            path = b / f"{board}-{mode}"
            syms = symbols(path.with_suffix(".nm").read_text())
            def addr(name):
                return syms[name][0]
            def size(name):
                return addr("__"+name+"_end__") - addr("__"+name+"_start__")
            flash = addr("__flash_binary_end") - 0x10000000
            ram = addr("__end__") - 0x20000000
            if mode == "stock":
                base = flash, ram
            mapping = path.with_suffix(".map").read_text()
            assert f"0x{addr('__flash_binary_end'):08x}" in mapping and ".time_critical.fm_table" in mapping
            for key, expected in [("4sineE",2048), ("8usbPitch",512), ("4waveE",1024),
                                  ("6points",512 if mode == "compact" else 0),
                                  ("starterL4keys",items["keys"] if mode in modes[2:] else 0)]:
                hits = [(a,n) for k,(a,n) in syms.items() if key in k and
                        (k.endswith("table") or key not in ("4sineE","4waveE"))]
                assert len(hits) == bool(expected) and all(0x20000000 <= a < addr("__end__") and n==expected for a,n in hits), (board,mode,key,hits)
            arm.writerow([board,mode,flash,flash-base[0],ram,ram-base[1],size("data"),size("bss"),
                          addr("__StackLimit")-addr("__end__"),512 if mode=="compact" else 0])
with (out / "studio.txt").open("w") as f:
    for mode in modes[1:]:
        log = (b / f"{mode}-test.log").read_text()
        assert "Studio passed" in log
        f.write(mode+" "+next(s for s in log.splitlines() if s.startswith("R64 Studio"))+"\n")
print((out / "arm.csv").read_text())
print((out / "objects.csv").read_text())
