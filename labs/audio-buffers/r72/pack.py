"""Freeze only YD digital samples, register records and verified handbacks."""

import hashlib
import io
import json
from pathlib import Path
import sys
import tarfile

HERE = Path(__file__).resolve().parent
LAB = HERE.parent
BUILD = LAB / "build/r72"
OUT = HERE / "results"


def collect(logs):
    reports = []
    with tarfile.open(OUT / "rotations.tar.xz", "w:xz") as archive:
        for log in logs:
            name = log.relative_to(BUILD).with_suffix("").as_posix().replace("/", "-")
            lines = log.read_text().splitlines()
            folder = Path(next(line for line in lines if line.startswith("/")))
            assert folder.parent == LAB / "build/r71"
            assert lines[-1].endswith("probe released")
            assert "idle slot 0 bridges off" in lines[-2]
            assert (
                sum(
                    "49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True"
                    in line
                    for line in lines
                )
                >= 6
            )
            assert (
                sum(
                    "MOVING True APC flagged True Counts 2 1 1 1 1" in line
                    for line in lines
                )
                >= 2
            )
            reports.append(
                name
                + "\n"
                + "\n".join(
                    line
                    for line in lines
                    if line.startswith(
                        (
                            "RP2040 SRAM ",
                            "OK PINS ",
                            "OK VERSION ",
                            "OK INFO ",
                            "49152 flash",
                            "MOVING ",
                            "diag ",
                        )
                    )
                    or line.endswith("GP4..9 OE clear")
                    or line[20:].startswith(
                        (" idle slot 0", " probe released", " {'devices':", " slot=")
                    )
                    and (" slot=" not in line or line in lines[-40:])
                )
            )
            for f in sorted(folder.glob("71*")):
                manifest = json.loads((f / "manifest.json").read_text())
                assert (
                    manifest["command"] == f.name and manifest["source"] == "R72 pins"
                )
                assert any(
                    manifest["image"] in line
                    for line in lines
                    if line.startswith("RP2040 SRAM ")
                )
                for leaf in ["manifest.json", "A", "B", "C"]:
                    data = (f / leaf).read_bytes()
                    item = tarfile.TarInfo(f"{name}/{f.name}/{leaf}")
                    item.size = len(data)
                    archive.addfile(item, io.BytesIO(data))
    (OUT / "handback.txt").write_text("\n\n".join(reports) + "\n")
    print(hashlib.sha256((OUT / "rotations.tar.xz").read_bytes()).hexdigest())


if __name__ == "__main__":
    collect([Path(x).resolve() for x in sys.argv[1:]])
