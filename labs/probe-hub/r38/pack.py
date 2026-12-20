"""Pack only frozen, fixed-size digital buffers. Never export the private SWD transcript."""

import hashlib
import io
import json
from pathlib import Path
import sys
import tarfile

HERE = Path(__file__).resolve().parent
RESULTS = HERE / "results"
MODES = "base pulse guard pad low high starve late lockout missed halt reset".split()


def freeze(folder, log):
    text = log.read_text()
    assert f"Trial {folder.resolve()}" in text and text.strip().endswith("probe released")
    assert text.count("49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True") == 6
    digest = text.split("SRAM image ")[1].split()[0]
    assert len(digest) == 64 and digest in (HERE / "bench.py").read_text()
    stats = {}
    with tarfile.open(RESULTS / "captures.tar.xz", "w:xz") as ar:
        for mode in MODES:
            path = folder / mode
            stats[mode] = json.loads((path / "stats.json").read_text())
            for b in "ABC":
                for ext in ("", ".rx"):
                    if ext and mode in ("low", "high", "reset"):
                        continue  # these partial captures do not fill the RX ring
                    raw = (path / (b + ext)).read_bytes()
                    assert len(raw) == (4224 if ext else stats[mode][b]["size"])
                    if not ext and (b, mode) != ("B", "reset"):
                        assert f"{mode} {b} {hashlib.sha256(raw).hexdigest()}" in text
                    item = tarfile.TarInfo(mode + "/" + b + ext)
                    item.size = len(raw)
                    ar.addfile(item, io.BytesIO(raw))
    (RESULTS / "stats.json").write_text(json.dumps(stats, indent=2) + "\n")
    # Only non-identifying verification summaries, pin maps and counters.
    lines = [
        line
        for line in text.splitlines()
        if line.startswith(
            (
                "diag ",
                "OK PINS ",
                "49152 flash bytes match",
                "MOVING ",
                "OK VERSION ",
                "SRAM image ",
            )
        )
        or line[20:].startswith(
            (
                " Verify silent handback",
                " idle slot 0",
                " probe released",
                " {'devices':",
                " address ",
            )
        )
    ]
    (RESULTS / "handback.txt").write_text("\n".join(lines) + "\n")


if __name__ == "__main__":
    freeze(*map(Path, sys.argv[1:]))
