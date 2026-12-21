"""Read the actual image and RAM span, including alignment and section gaps."""
import csv
from pathlib import Path
from subprocess import check_output
import sys

out = Path("build-r119/arm")
bare = check_output(["arm-none-eabi-nm", "-S", str(out/"endpoints.o")], text=True)
objects = {row[3]:int(row[1],16) for row in map(str.split, bare.splitlines()) if row[2]=="B"}
assert objects == {"octave":1676,"echo":72044}, bare
writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(("board", "core", "clock_mhz", "flash_B", "main_sram_through_bss_B",
                 "main_sram_free_B", "after_2KiB_heap_B", "bus_B", "station_B",
                 "stack_reserved_B", "largest_station_function_B", "largest_frame"))
for role, platform in zip("ABC", ("r9_weact", "pico", "pico")):
    root = out / platform
    elf = root / f"r119_{role}.elf"
    nm = check_output(["arm-none-eabi-nm", "-S", str(elf)], text=True)
    symbols = {line.split()[-1]: line.split() for line in nm.splitlines() if line.strip()}

    def address(name):
        return int(symbols[name][0], 16)

    def data(suffix):
        [row] = [v for k, v in symbols.items() if k.endswith(suffix)]
        assert row[2].lower() == "b", row
        return int(row[1], 16)

    sizes = check_output(["arm-none-eabi-size", "-A", str(elf)], text=True)
    sections = {x.split()[0]:int(x.split()[1]) for x in sizes.splitlines() if x.startswith(".")}
    top = address("__StackLimit")
    static = address("__bss_end__")
    free = top - static
    scratch = address("__StackTop") - top
    assert scratch == 8192 and sections[".stack_dummy"] == 4096
    assert not sections[".scratch_x"] and not sections[".scratch_y"]
    assert free - sections[".heap"] >= (32768 if role=="A" else 16384)
    [usage] = (root / f"CMakeFiles/r119_{role}.dir").rglob("*station.cpp.su")
    stack = []
    for line in usage.read_text().splitlines():
        fun, size, kind = line.split("\t")
        stack.append((int(size), fun.split("(")[0].split(":")[-1]))
    largest, name = max(stack)
    assert data("3busE")==40960
    writer.writerow([role, "M33" if role=="A" else "M0+", 120,
                     address("__flash_binary_end")-0x10000000,
                     static-0x20000000, free, free-sections[".heap"],
                     data("3busE"), data("7stationE"), sections[".stack_dummy"], largest, name])
