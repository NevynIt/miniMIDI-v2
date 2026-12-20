"""Offline R33 replay. No serial, USB, audio backend, or private files."""

import argparse
import csv
import gzip
import hashlib
import subprocess
from pathlib import Path

from board import APP_BYTES, APP_SHA, BUILD, RAM_SHA, check, verify_ram
from measure import reference, validate

LAB = Path(__file__).resolve().parents[1]
RESULTS = LAB / "r33/results"


def rows(path):
    with path.open(newline="") as f:
        return list(csv.DictReader(f))


def baseline():
    old = [
        r
        for r in rows(LAB / "spread/results/bench.csv")
        if (r["check"], r["board"], r["mode"]) == ("fixed", "A", "0")
    ]
    check(len(old) == 2, "missing R22 solo baseline")
    for row in old:
        pcm, digest = reference(int(row["width"]), int(row["slots"]))
        check(row["hash"] == digest, "R22 rolling trace")
        if row["end"] == "1":
            check(
                hashlib.sha256(pcm).hexdigest()
                == row["sha256"]
                == "b7272c9eb26fa610003e76764d4d21962eae34f79a79a74b49f4e47e514bb604",
                "R22 capture",
            )
        check(
            (int(row["voices"]), int(row["slots"]), int(row["work"]), int(row["late"]))
            in {(18, 3300, 625, 0), (21, 1292, 698, 171)},
            "R22 baseline drift",
        )
    print("R22 matched both solo trace hashes and the completed capture digest.")


def replay():
    raw = gzip.decompress((RESULTS / "timing.bin.gz").read_bytes())
    check(
        hashlib.sha256(raw).hexdigest()
        == "0eb85733a5ef3ca6af5e4370305df7d29693d009b12af090b3ce5ce718079f92",
        "timing array",
    )
    runs = rows(RESULTS / "bench.csv")
    pos = samples = complete = 0
    limits = {}
    seen = set()
    for r in runs:
        n = int(r["slots"])
        check(r["time"] not in seen, "duplicate take")
        seen.add(r["time"])
        proof = validate(r, raw[pos : pos + n * 8])
        for key, value in proof.items():
            check(str(value) == r[key], f"{r['time']} {key}")
        samples += proof["measuredSamples"]
        pos += n * 8
        mhz, voices = int(r["hz"]) // 1000000, int(r["voices"])
        check(r["image"] in ("ram33", "fm33") and mhz in (120, 150), "profile")
        if r["end"] == "complete":
            complete += 1
            check(n == 3300 and r["late"] == "0", "incomplete or late")
            kind = "buffered" if int(r["slow"]) else "strict"
        else:
            check(
                r["end"] == "overrun"
                and (mhz, voices, n, int(r["late"]))
                in {(120, 33, 1208, 94), (150, 42, 1197, 84)},
                "unexpected failure",
            )
            kind = "overrun"
        if r["image"] == "fm33":
            limits.setdefault((mhz, kind), []).append(voices)
    check((len(runs), complete, pos, samples) == (23, 19, len(raw), 1718720), "totals")
    print(
        f"R33 matched {len(runs)} capture digests and rolling hashes, {samples:,} samples, {pos // 8:,} jobs."
    )
    for mhz, expected in ((120, (27, 30, 33)), (150, (36, 39, 42))):
        result = tuple(
            f(limits[mhz, k])
            for f, k in ((max, "strict"), (max, "buffered"), (min, "overrun"))
        )
        check(result == expected, "observed boundaries")
        for kind, v in zip(("strict", "buffered", "overrun"), result):
            check(limits[mhz, kind].count(v) == 2, "missing repeat")
        print(
            f"{mhz} MHz   inside budget {result[0]}   buffered {result[1]}   overrun {result[2]} voices"
        )


def images():
    for name in RAM_SHA:
        verify_ram(name)
    app = (BUILD / "fm33.bin").read_bytes()
    check(
        len(app) == 53528
        and hashlib.sha256(app.ljust(APP_BYTES, b"\xff")).hexdigest() == APP_SHA,
        "different flash build",
    )
    names = subprocess.check_output(
        ["arm-none-eabi-nm", "-C", BUILD / "fm33.elf"], text=True
    )
    for symbol in (
        "20045d38 B __bss_end__",
        "20080000 A __StackBottom",
        "20082000 R __StackTop",
        "2000153c T take(",
        "20003460 t short dsp::(anonymous namespace)::voice<2>",
        "200098f4 t dsp::(anonymous namespace)::wave(unsigned long)::table",
    ):
        check(symbol in names, "different placement " + symbol)
    print(
        "Byte-identical RAM trials and installed application. M33 kernel and table in SRAM."
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--images", action="store_true", help="also check the pinned cross-build"
    )
    args = parser.parse_args()
    baseline()
    replay()
    if args.images:
        images()
