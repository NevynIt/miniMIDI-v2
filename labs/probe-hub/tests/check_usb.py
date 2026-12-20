"""Check actual linked USB descriptor bytes, including interface associations."""

import subprocess
import sys
import struct
from pathlib import Path
import tempfile

elf = sys.argv[1]
four = "-four." in elf
ports = 4 if four else 3
cdc = 1 + ports
table = subprocess.check_output(["arm-none-eabi-nm", "-S", elf], text=True)


def symbol(name):
    for line in table.splitlines():
        if line.endswith(" " + name):
            addr, size, *_ = line.split()
            return int(addr, 16), int(size, 16)
    raise RuntimeError(name)


addr, n = symbol("desc_configuration")
with tempfile.TemporaryDirectory() as d:
    from_file = Path(d) / "config"
    subprocess.run(
        ["arm-none-eabi-objcopy", "-O", "binary", "-j", ".data", elf, str(from_file)],
        check=True,
    )
    sections = subprocess.check_output(["arm-none-eabi-objdump", "-h", elf], text=True)
    base = int(
        next(l.split()[3] for l in sections.splitlines() if l.split()[1:2] == [".data"]),
        16,
    )
    contents = from_file.read_bytes()
    data = contents[addr - base : addr - base + n]
    # Read the table used by the compiled control handler. Compare it to
    # the GPIO numbers in the guide, including the reserved RUN pins.
    address, length = symbol("_ZL4pins")
    raw = contents[address - base : address - base + length]
    assert len(raw) == 6 * ports
    rows = list(struct.iter_unpack("6B", raw))
    if four:
        import csv

        assert rows == [
            (2, 3, 0, 1, 255, 0),
            (6, 7, 4, 5, 255, 1),
            (11, 12, 9, 10, 255, 2),
            (28, 29, 26, 27, 255, 2),
        ]
        signals = [v for row in rows for v in row[:4]]
        assert len(set(signals)) == 16 and not set(signals) & {8, 13, 14, 15, 16}
        assert b"Pico Debug Hub 4 (CMSIS-DAP)\0" in contents
        assert b"Target 4 UART\0" in contents
        assert "watchdog_reset" not in table
        with open("r74/connectors.csv", newline="") as guide:
            cables = list(csv.DictReader(guide))
        assert len(cables) == ports
        for slot, (row, cable) in enumerate(zip(rows, cables), 1):
            assert int(cable["Port"]) == slot and cable["Ground"] == "GND"
            assert (
                tuple(int(cable[k]) for k in ("SWCLK", "SWDIO", "Probe TX", "Probe RX")) == row[:4]
            )
            assert cable["Engine"] == ("UART0", "UART1", "PIO1")[row[5]]
    else:
        import re

        wiring = Path("docs/wiring.md").read_text()
        bench, sides = "-bench." in elf, "-sides." in elf
        heading = (
            "Long edges only"
            if bench
            else "Earlier sides profile" if sides else "Original hub profile"
        )
        wiring = wiring.split("### " + heading + "\n", 1)[1].split("\n### ", 1)[0]
        for i, label in enumerate(["Debug header SWCLK", "Debug header SWDIO", "GP1 RX", "GP0 TX"]):
            text = next(line for line in wiring.splitlines() if line.startswith("| " + label))
            guide = [int(re.search(r"GP([0-9]+)", cell).group(1)) for cell in text.split("|")[2:5]]
            assert guide == [row[i] for row in rows], (label, guide, rows)
        assert [row[4] for row in rows] == ([255] * 3 if sides or bench else [1, 26, 27])
        assert [row[5] for row in rows] == (
            [2, 0, 1] if bench else [2 if "-pio1." in elf else 1, 0, 2]
        )
        signals = {n for row in rows for n in row[:5] if n != 255}
        if sides or bench:
            assert signals == set(range(8)) | {26, 27, 28, 29}
        else:
            assert len(signals) == 15
        if bench:
            import csv

            assert rows[1][:2] == (3, 2)  # reversed B clock/data pair
            with open("docs/bench-wires.csv", newline="", encoding="utf-8") as f:
                cables = {(r["From"], r["To"]) for r in csv.DictReader(f)}
            for label, (clk, dio, tx, rx, _, _) in zip("ABC", rows):
                assert (f"Probe GP{clk}", f"{label} debug CK") in cables
                assert (f"Probe GP{dio}", f"{label} debug IO") in cables
                assert (f"Probe GP{tx} TX", f"{label} GP1 (p2)") in cables
                assert (f"{label} GP0 (p1)", f"Probe GP{rx} RX") in cables
    assert "__wrap_dcd_event_handler" in table
assert len(data) == n == struct.unpack_from("<H", data, 2)[0] and data[4] == 1 + 2 * cdc
eps = set()
interfaces = []
pairs = []
# SDK 2.1.1 usb_device_dpram_t.epx_data follows both fixed EP0 buffers.
used = 0x180
while data:
    size, kind = data[:2]
    assert 2 <= size <= len(data)
    if kind == 5:
        ep = data[2]
        assert ep not in eps and 0 < (ep & 127) <= 15
        eps.add(ep)
        used += 128 if data[3] == 2 else 64
    elif kind == 4:
        interfaces.append((data[2], data[5], data[8]))
    elif kind == 11:
        pairs.append(tuple(data[2:4]))
    data = data[size:]
assert pairs == [(2 * i + 1, 2) for i in range(cdc)]
assert interfaces == [(0, 255, 4)] + [
    p for i in range(cdc) for p in ((2 * i + 1, 2, i + 5), (2 * i + 2, 10, 0))
]
expected = {1, 0x81}
for i in range(cdc):
    expected.update((0x82 + 2 * i, 3 + 2 * i, 0x83 + 2 * i))
assert eps == expected and used == 0x180 + 256 + cdc * 320 < 4096
print(
    f"{elf}: {cdc+1} functions, {len(interfaces)} interfaces, {len(eps)} non-control endpoints, DPRAM {used}/4096"
)


def program(name):
    if name + "_program_instructions" not in table:
        return ()
    symbol_name = next(
        l.split()[-1] for l in table.splitlines() if l.endswith(name + "_program_instructions")
    )
    pos, length = symbol(symbol_name)
    return struct.unpack("<" + "H" * (length // 2), contents[pos - base : pos - base + length])


if "-rescue." not in elf:
    assert len(program("probe")) == 11
    tx, rx = program("hub_tx"), program("hub_rx")
    assert len(tx) + len(rx) == 14

    # Guard the timing derivation against instruction changes, permitting changes
    # in delay fields so a mismatched baud or sample point fails the byte test.
    def cycles(op, mask=31):
        return 1 + ((op >> 8) & mask)

    assert [op & ~0x700 for op in tx] == [0x98A0, 0xF027, 0x6001, 0x0042]
    assert [op & ~0x1F00 for op in rx] == [
        0x2020,
        0xE027,
        0x4001,
        0x0042,
        0xC8,
        0xC014,
        0x20A0,
        9,
        0x8000,
        0xA042,
    ]
    stop, start, shift, loop = [cycles(x, 7) for x in tx]
    assert start == stop == shift + loop == 8
    first = cycles(rx[0]) + cycles(rx[1])
    stride = cycles(rx[2]) + cycles(rx[3])
    for byte in range(256):
        line = (
            [0] * start + sum(([byte >> i & 1] * (shift + loop) for i in range(8)), []) + [1] * stop
        )
        for skew in (0.98, 1, 1.02):
            for phase in (0, 0.5, 0.99):
                samples = [line[int((phase + first + stride * k) * skew)] for k in range(9)]
                assert samples[8] and sum(bit << i for i, bit in enumerate(samples[:8])) == byte
    led = program("status_rgb")
    if "-led." in elf:
        assert len(led) == 4
        assert cycles(led[0], 15) + cycles(led[1], 15) + cycles(led[2], 15) == 10
        assert cycles(led[2], 15) == cycles(led[3], 15)
    else:
        assert not led
