"""Report flash, static RAM and linker reservations from the linked images."""

from pathlib import Path
import subprocess

print(
    "profile flash_bytes static_ram_bytes heap_min stack reserve_total free_unreserved"
)
for elf in sorted(Path("artifacts/zero").glob("*.elf")):
    table = subprocess.check_output(["arm-none-eabi-nm", str(elf)], text=True)
    symbols = {
        row[2]: int(row[0], 16)
        for line in table.splitlines()
        if len(row := line.split()) == 3 and row[2].startswith("__")
    }
    size = subprocess.check_output(["arm-none-eabi-size", "-A", str(elf)], text=True)
    sections = {
        line.split()[0]: int(line.split()[1])
        for line in size.splitlines()
        if line.startswith(".")
    }
    ram = (
        symbols["__bss_end__"]
        - 0x20000000
        + sections[".scratch_x"]
        + sections[".scratch_y"]
    )
    flash = symbols["__flash_binary_end"] - symbols["__flash_binary_start"]
    stack = symbols["__StackTop"] - symbols["__StackBottom"]
    heap = sections[".heap"]
    used = ram + stack + heap
    assert used < 264 * 1024 and flash < 2 * 1024 * 1024
    print(elf.stem.split("-")[-1], flash, ram, heap, stack, used, 264 * 1024 - used)
