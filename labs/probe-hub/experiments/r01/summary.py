"""Rebuild one row per mic per acoustic trial from the numeric log, offline.

With --private also check the recordings on the bench. No output contains PCM.
"""

import argparse
import csv
import math
from pathlib import Path
import re
import sys
import wave


def require(ok):
    if not ok:
        raise ValueError("Invalid or incomplete measurement")


def review(path, row, fields):
    import numpy as np
    from analyze import measure

    with wave.open(str(path), "rb") as f:
        require(f.getparams()[:4] == (1, 4, 48000, 7680))
        data = np.frombuffer(f.readframes(7680), "<i4").astype(np.int64)
    require(not np.any(data & 255))
    x = data >> 8
    require(fields["signal"] == f"{max(abs(x))},{x @ x}")
    m = measure(x, int(row.get("hz", 1000)))
    if "hz" in row:
        for i, k in enumerate(("fixed2k", "fixed4k")):
            require(abs(float(row[k]) - m["fixed"][i]) <= 0.0051)
    for k in ("peak", "rms", "apparent"):
        require(abs(float(row[k]) - m[k]) <= 0.0051)
    for i in range(5):
        require(abs(float(row[f"H{i+1}"]) - m["h"][i]) <= 0.0051)
        require(abs(float(row[f"margin{i+1}"]) - m["above"][i]) <= 0.0051)


def rows(log, private=None):
    bursts = re.split(r"(?m)^(?=Sat Dec 19 )", log)
    for block in bursts:
        step = re.match(
            r"Sat Dec 19 (\S+) 2026 UTC ([AC])(\d+)([NS]?) (R01|R30) (\w+)", block
        )
        if not step:
            continue
        start, speaker, db, tag, trial, build = step.groups()
        require(bool(tag) == (trial == "R30"))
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
        fixed = re.findall(r"^fixed 2 and 4 kHz dBFS (\S+) (\S+)$", block, re.M)
        if tag:
            require(len(fixed) == 2)
            hz = 1000 if tag == "N" else 1200
            require(all(b["hz"] == str(hz) for b in boards.values()))
        for idx, (mic, stamp, h, above, ratio) in enumerate(records):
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
            if tag:
                row.update(hz=hz, fixed2k=fixed[idx][0], fixed4k=fixed[idx][1])
            if private:
                review(private / f"{stamp}-{speaker}{db}{tag}-{mic}.wav", row, a)
            yield row


def silence(log):
    """20 ms meter summaries. Use the same settled 180–420 ms interval on each run."""

    def db(amplitude):
        return round(20 * math.log10(max(amplitude, 1e-8) / 8388608), 2)

    for block in re.split(r"(?m)^(?=Sat Dec 19 )", log):
        step = re.match(r"Sat Dec 19 (\S+) 2026 UTC (meterA|meterB|zero) R30 ", block)
        if not step:
            continue
        start, mode = step.groups()
        require(block.strip().endswith("END idle"))
        meters = re.findall(r"^END ok ([AB]) [MZ] 0 (.+)$", block, re.M)
        require(
            [mic for mic, _ in meters] == (["A", "B"] if mode == "zero" else [mode[-1]])
        )
        for mic, line in meters:
            data = dict(field.split("=", 1) for field in line.split())
            require(data["frames"] == "20160" and data["hz"] == "0")
            require(not any(int(data[k]) for k in ("clip", "lost", "right")))
            bins = [
                tuple(map(int, b.split(",")))
                for b in data["bins"].strip("/").split("/")
            ]
            require(len(bins) == 21)
            for peak, energy, total in bins:
                require(960 * peak**2 >= energy and 960 * energy >= total**2)
            for name, part in (("floor", bins[6:9]), ("signal", bins[9:17])):
                require(
                    (max(b[0] for b in part), sum(b[1] for b in part))
                    == tuple(map(int, data[name].split(",")))
                )
            _, e, t = bins[1]
            settled = bins[9:]
            yield dict(
                utc=start,
                mode=mode,
                mic=mic,
                peak_0_40=db(max(b[0] for b in bins[:2])),
                dc_percent_20_40=round(100 * t**2 / (960 * e), 2) if e else 0,
                peak_120_180=db(max(b[0] for b in bins[6:9])),
                rms_160_180=db(math.sqrt(bins[8][1] / 960)),
                raw_rms_180_420=db(math.sqrt(sum(b[1] for b in settled) / 11520)),
                ac_rms_180_420=db(
                    math.sqrt(sum(b[1] - b[2] ** 2 / 960 for b in settled) / 11520)
                ),
                rms_180_340=db(math.sqrt(sum(b[1] for b in bins[9:17]) / 7680)),
            )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("--private", type=Path)
    parser.add_argument("--silence", action="store_true")
    args = parser.parse_args()
    log = args.log.read_text()
    measured = list(silence(log) if args.silence else rows(log, args.private))
    require(measured)
    writer = csv.DictWriter(sys.stdout, measured[0].keys(), lineterminator="\n")
    writer.writeheader()
    writer.writerows(measured)


if __name__ == "__main__":
    main()
