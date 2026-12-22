"""Price linked code, SRAM alignment holes and selected PIO instructions."""
import re
import subprocess
from pathlib import Path

root = Path(__file__).resolve().parents[1] / "build/r120"


def inspect(file, role, combined=False):
    symbols = subprocess.check_output(["arm-none-eabi-nm", "-SC", file], text=True)
    size = subprocess.check_output(["arm-none-eabi-size", file], text=True)
    text, data, bss = map(int, size.splitlines()[1].split()[:3])

    def address(name):
        return int(re.search(rf"^([0-9a-f]+) \w {name}$", symbols, re.M)[1], 16)

    def extent(name):
        match = re.search(rf"^([0-9a-f]+) ([0-9a-f]+) \w {re.escape(name)}$", symbols, re.M)
        assert match, name
        return tuple(int(k, 16) for k in match.groups())

    def pio(program):
        return sum(extent(name+"_program_instructions")[1] // 2 for name in program)

    limit, end = address("__StackLimit"), address("__end__")
    assert limit - end >= (32768 if role == "A" else 16384)
    assert address("__StackTop") - address("__StackBottom") == 4096
    name = "transport" if combined else "bus"
    start, budget = extent("(anonymous namespace)::" + name)
    assert start % 8192 == 0 and budget == (16384 if role == "D" else 40960)
    pios = [0, pio(["r9_listen"]), 0]
    if role != "D":
        pios[1] += pio(["r9_lead" if role == "A" else "r9_follow"])
    if combined:
        assert not file.with_suffix(".uf2").exists()
        for symbol in ("pio_usb_host_init", "r120_budget", "r97::speaker"):
            extent(symbol)
        # One TX variant loaded at a time, plus both receive programs.
        pios[0] = pio(["usb_tx_dpdm", "usb_edge_detector", "usb_nrzi_decoder"])
        pios[2] = pio(["r97_mono"])
        assert pios == [32, 9, 22]
        assert extent("(anonymous namespace)::r120Egress")[1] == 1560
        assert extent("(anonymous namespace)::r120Ingress")[1] == 1560
    else:
        for forbidden in ("pio_usb_host_init", "r97::", "r97_mono", "spi_init", "tuh_init"):
            assert forbidden not in symbols, forbidden
        assert ("stdio_usb_init" in symbols) == (role in "AC")
        assert ("i2c_init" in symbols) == (role == "A")
        assert ("r9_lead_program" in symbols) == (role == "A")
        assert ("r9_follow_program" in symbols) == (role in "BC")
        if role == "D":
            assert "mm_request_update" in symbols and "reset_usb_boot" not in symbols
        assert pios[1] == {"A":9, "B":11, "C":11, "D":5}[role]
    label = "APC link only" if combined else "fixture "+role
    print(f"{label:<14} {text:>6} {data:>4} {bss:>6} {end-0x20000000:>7} "
          f"{limit-end:>7} {budget:>6}   {'/'.join(map(str,pios))}")


print("image            text data    bss  to_end    free    bus   PIO0/1/2")
for role in "ABCD":
    board = "r9_weact" if role == "A" else "pico"
    inspect(root / f"arm/{board}/r120_{role}.elf", role)
inspect(root / "link-study/labs/apc-emulator/build/r101/link-only/apc_live.elf", "A", True)
