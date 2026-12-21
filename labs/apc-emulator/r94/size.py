"""R76 map boundaries, including the cached sample and the full state owner."""
import csv
import sys
from pathlib import Path

root = Path(sys.argv[1])
result = root / "results/links.csv"
with result.open("w") as f:
    rows = csv.writer(f, lineterminator="\n")
    rows.writerow(["board", "image", "flash", "delta_flash", "static_ram", "delta_ram"])
    for board in ("pico2", "pico"):
        for image in ("stock", "trio"):
            prefix = root / f"{board}-{image}"
            table = {}
            for line in prefix.with_suffix(".nm").read_text().splitlines():
                words = line.split()
                if len(words) >= 3:
                    table[words[-1]] = int(words[0], 16)
            if image == "trio":
                assert {"startReed", "perform", "readback", "renderReed", "led",
                        "revision", "turn"} <= table.keys()
            end = table["__flash_binary_end"]
            assert f"0x{end:08x}" in prefix.with_suffix(".map").read_text()
            flash = end - 0x10000000
            ram = table["__end__"] - 0x20000000
            assert flash < 2031616 and ram < (248 if board == "pico" else 504) * 1024
            if image == "stock":
                baseline = flash, ram
            rows.writerow([board, image, flash, flash-baseline[0], ram, ram-baseline[1]])
print(result.read_text())
