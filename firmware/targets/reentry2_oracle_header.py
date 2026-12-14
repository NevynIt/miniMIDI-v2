"""Generate host-only table literals from the hash-checked Architect fixture."""
import json
from pathlib import Path
import re
import sys


def row_text(values):
    def literal(v):
        if v == "g":
            return "O_OLD"
        if v == "g+1":
            return "O_NEW"
        if not isinstance(v, int) or not 0 <= v < 2**31:
            raise ValueError(f"unexpected oracle value: {v!r}")
        return str(v)
    return "    {" + ", ".join(map(literal, values)) + "},"


def packet(s):
    if s is None:
        return [0, 0, 0, 0]
    note = bytes.fromhex(s)
    cin = note[0] >> 4
    if len(note) != 3 or cin not in (8, 9):
        raise ValueError(f"unexpected MIDI fixture: {s}")
    return [cin, *note]


def main():
    src, dst = map(Path, sys.argv[1:])
    fixture = json.loads(src.read_text(encoding="utf-8"))
    header = fixture["headerLE32"]
    rows = fixture["rows6LE32"]
    snapshots = fixture["snapshots"]
    sends, receives = [], []
    for step in fixture["steps"]:
        if step.startswith("MIDI"):
            match = re.fullmatch(r"MIDI TX ([0-9A-F]{6})(?: / RX ([0-9A-F]{6}))?", step)
            if not match:
                raise ValueError(f"unexpected MIDI step: {step}")
            sends.append(packet(match[1]))
            receives.append(packet(match[2]))
    if (fixture["version"] != "T023-v1" or len(header) != 41 or
            len(rows) != 23 or any(len(row) != 6 for row in rows) or
            len(snapshots) != 7 or len(sends) != 6 or
            any(len(row) != 11 or row[0] != f"J{i}" for i, row in enumerate(snapshots)) or
            any(not re.fullmatch(r"[a-zA-Z][a-zA-Z0-9]*", name) for name in header)):
        raise ValueError("unexpected T023 oracle shape")
    lines = [
        "/* Generated from frozen T023 oracle.json, host only. */",
        "#include <stdint.h>",
        "enum { O_OLD = -1, O_NEW = -2 };",
        "enum { " + ", ".join("O_" + name for name in header) + ", O_WORDS };",
    ]
    for name, length, values, field in (
        ("o_rows", 6, rows, "int32_t"),
        ("o_snapshots", 10, [row[1:] for row in snapshots], "int32_t"),
        ("o_sends", 4, sends, "uint8_t"),
        ("o_receives", 4, receives, "uint8_t"),
    ):
        lines += [f"static const {field} {name}[{len(values)}][{length}] = {{",
                  *map(row_text, values), "};"]
    dst.write_text("\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
