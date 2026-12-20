"""Condense the two complete firmware link maps and per-function stack reports."""

import csv
from pathlib import Path

b = Path(__file__).resolve().parents[1] / "build-r18"
out = b / "results"
out.mkdir(exist_ok=True)
with (out / "arm.csv").open("w") as f, (out / "stack.csv").open("w") as s:
    memory, frames = (
        csv.writer(f, lineterminator="\n"),
        csv.writer(s, lineterminator="\n"),
    )
    memory.writerow(
        ["board", "version", "flashSpan", "staticSRAM", "data", "bss", "heapCeiling"]
    )
    frames.writerow(["board", "symbol", "bytes"])
    for board in ["pico", "pico2"]:
        for version in ["baseline", "edit"]:
            tag = b / f"{version}-{board}"
            nm = {
                row[2]: int(row[0], 16)
                for row in map(
                    str.split, tag.with_suffix(".nm").read_text().splitlines()
                )
                if len(row) == 3
            }
            assert ("mm_r18_control" in nm) == (version == "edit")
            sections = {
                row[0]: int(row[1])
                for row in map(
                    str.split, tag.with_suffix(".size").read_text().splitlines()
                )
                if len(row) == 3 and row[0].startswith(".")
            }
            memory.writerow(
                [
                    board,
                    version,
                    nm["__flash_binary_end"] - 0x10000000,
                    nm["__end__"] - 0x20000000,
                    sections[".data"],
                    sections[".bss"],
                    nm["__StackLimit"] - nm["__end__"],
                ]
            )
        reports = b / "full/labs/usb-descriptors/build" / board
        stack = [
            line.split("\t")
            for path in reports.rglob("*.su")
            for line in path.read_text().splitlines()
        ]
        for symbol in [
            "mm_r18_control",
            "studio::editCommand",
            "r18::Live::stage",
            "r18::bind",
            "r18::staging::band::install",
            "dsp::load",
            "engine::process",
            "r18::Live::process",
            "r18::Live::publish",
        ]:
            frames.writerow(
                [
                    board,
                    symbol,
                    max(int(row[1]) for row in stack if " " + symbol + "(" in row[0]),
                ]
            )
lines = [
    line
    for line in (b / "rig.log").read_text().splitlines()
    if line.startswith(("Unified Studio mode", "Studio passed"))
]
assert len(lines) == 4 and all(line.endswith("mismatches 0") for line in lines[:3])
(out / "studio.txt").write_text("\n".join(lines) + "\n")
print((out / "arm.csv").read_text())
