"""Rebuild one row per mic per R01 burst from the numeric log, offline.

With --private also check the recordings on the bench. No output contains PCM.
"""

import argparse
import csv
from pathlib import Path
import re
import sys
import wave


def require(ok):
    if not ok:
        raise ValueError("Invalid or incomplete R01 measurement")


def review(path, row, fields):
    import numpy as np
    from analyze import measure

    with wave.open(str(path), "rb") as f:
        require(f.getparams()[:4] == (1, 4, 48000, 7680))
        data = np.frombuffer(f.readframes(7680), "<i4").astype(np.int64)
    require(not np.any(data & 255))
    x = data >> 8
    require(fields["signal"] == f"{max(abs(x))},{x @ x}")
    m = measure(x)
    for k in ("peak", "rms", "apparent"):
        require(abs(float(row[k]) - m[k]) <= 0.0051)
    for i in range(5):
        require(abs(float(row[f"H{i+1}"]) - m["h"][i]) <= 0.0051)
        require(abs(float(row[f"margin{i+1}"]) - m["above"][i]) <= 0.0051)


def rows(log, private=None):
    bursts = re.split(r"(?m)^(?=Sat Dec 19 )", log)
    for block in bursts:
        step = re.match(r"Sat Dec 19 (\S+) 2026 UTC ([AC])(\d+) R01 (\w+)", block)
        if not step:
            continue
        start, speaker, db, build = step.groups()
        require(block.strip().endswith("END idle"))
        boards = {}
        for role, line in re.findall(r"^END ok ([ABC]) (.+)$", block, re.M):
            require(line.startswith(f"{speaker} {db} "))
            boards[role] = dict(re.findall(r"(\w+)=([\d,]+)", line))
        require(set(boards) == set("ABC"))
        for fields in boards.values():
            require(int(fields["frames"]) == 20160)
            require(not any(int(fields[k]) for k in ("right", "lost", "clip")))
        records = re.findall(
            r"mic ([AB]) (\d+) CRC OK\nfundamental and H2-H5 peak dBFS (.+)\n"
            r"dB above adjacent bins (.+) apparent H2-H5 dBc (.+)",
            block,
        )
        require([r[0] for r in records] == ["A", "B"])
        for mic, stamp, h, above, ratio in records:
            levels = dict(
                (k, (r, p))
                for k, r, p in re.findall(
                    rf"^{mic} (\w+) dBFS rms (\S+) peak (\S+)", block, re.M
                )
            )
            a = boards[mic]
            row = dict(
                utc=start,
                source=speaker,
                drive_peak=-int(db),
                mic=mic,
                first=8640,
                count=7680,
                pre_rms=levels["floor"][0],
                rms=levels["signal"][0],
                peak=levels["signal"][1],
                post_rms=levels["post"][0],
                clip=a["clip"],
                lost=a["lost"],
            )
            for label, series in [("H", h), ("margin", above)]:
                require(len(series.split()) == 5)
                for n, value in enumerate(series.split(), 1):
                    row[f"{label}{n}"] = value
            row.update(
                apparent=ratio, elapsed_us=a["elapsed"], gap_us=a["gap"], build=build
            )
            if private:
                review(private / f"{stamp}-{speaker}{db}-{mic}.wav", row, a)
            yield row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--private", type=Path)
    args = parser.parse_args()
    measured = list(rows(args.log.read_text(), args.private))
    require(measured)
    writer = csv.DictWriter(sys.stdout, measured[0].keys(), lineterminator="\n")
    writer.writeheader()
    writer.writerows(measured)


if __name__ == "__main__":
    main()
