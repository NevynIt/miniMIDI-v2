"""Whitelist digital measurements only. No raw bench logs on the page."""

import hashlib
import io
import json
from pathlib import Path
import sys
import tarfile

HERE = Path(__file__).resolve().parent
OUT = HERE / "results"
MODES = dict(
    control="base missed normal join noA noB noC delay old wrong lost loseA loseB loseC post recover".split(),
    faults="normal periodic interval perframe missing repeat invalid starve late low high resume halt haltbad pad recover reset".split(),
)


def freeze(names):
    records = []
    with tarfile.open(OUT / "captures.tar.xz", "w:xz") as archive:
        for name in names:
            series = name.rstrip("0123456789")
            log = (HERE.parent / "build/r67" / (name + ".log")).read_text()
            folder = Path(log.split("Trial ")[1].splitlines()[0])
            digest = log.split("SRAM image ")[1].split()[0]
            assert digest in (HERE / "bench.py").read_text()
            assert (
                log.count(
                    "49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True"
                )
                == 6
            )
            assert log.count("MOVING True APC flagged True Counts 2 1 1 1 1") == 2
            assert log.strip().endswith("probe released")
            records.append(
                name
                + "\n"
                + "\n".join(
                    line
                    for line in log.splitlines()
                    if line.startswith(
                        (
                            "OK PINS ",
                            "OK VERSION ",
                            "SRAM image ",
                            "49152 flash bytes match",
                            "MOVING ",
                            "diag ",
                        )
                    )
                    or line[20:].startswith(
                        (
                            " No grant,",
                            " Verify silent handback",
                            " idle slot 0",
                            " probe released",
                            " {'devices':",
                        )
                    )
                )
            )
            for mode in MODES[series]:
                d = folder / mode
                s = json.loads((d / "stats.json").read_text())
                files = ["stats.json"]
                for b in "ABC":
                    raw = (d / b).read_bytes()
                    assert len(raw) == s[b]["size"]
                    if (mode, b) != ("reset", "B"):
                        assert f"{mode} {b} {hashlib.sha256(raw).hexdigest()}" in log
                    assert (d / (b + ".rx")).stat().st_size == 4224
                    files.extend([b, b + ".rx"])
                    if mode not in ("base", "missed"):
                        assert (d / (b + ".ack")).stat().st_size == 224
                        files.append(b + ".ack")
                if mode not in ("base", "missed"):
                    files.append("proof.json")
                for file in files:
                    data = (d / file).read_bytes()
                    item = tarfile.TarInfo("/".join((name, mode, file)))
                    item.size = len(data)
                    archive.addfile(item, io.BytesIO(data))
    (OUT / "handback.txt").write_text("\n\n".join(records) + "\n")
    print(hashlib.sha256((OUT / "captures.tar.xz").read_bytes()).hexdigest())


if __name__ == "__main__":
    freeze(sys.argv[1:])
