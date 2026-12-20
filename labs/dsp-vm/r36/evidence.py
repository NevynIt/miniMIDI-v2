"""Check the digital capture on the host. Replay later by regenerating the reference."""

import csv
import gzip
import hashlib
import io
import json
import struct
import subprocess
import sys
from pathlib import Path
from statistics import median

lab = Path(__file__).resolve().parents[1]
out = lab / "build-r36"
here = lab / "r36/results"
stages = [
    "counter",
    "open",
    "family",
    "refused",
    "move33",
    "addVM",
    "firstVM",
    "share",
    "move37",
    "resume",
    "fixups",
    "unload",
    "move63",
    "after63",
    "separate",
    "separateVM",
    "packLoadFirst",
    "moveAndResume",
]


def digest(data, word=False):
    h = 2166136261
    for v in (x[0] for x in struct.iter_unpack("<H" if word else "<B", data)):
        h = ((h ^ v) * 16777619) & 0xFFFFFFFF
    return f"{h:08x}"


def columns(data, fmt):
    return list(zip(*struct.iter_unpack(fmt, data)))


def validate(row, times, pcm=None):
    key = row["key"]
    n = int(row["n"])
    bus = int(key[1])
    assert len(times) == int(row["trace"]) and int(row["bus"]) == bus
    assert int(row["hz"]) == 150000000 and abs(int(row["khz"]) - 150000) < 250
    for i, k in enumerate(("ram", "flash")):
        assert bool(bus & (1 << i)) == (int(row[k]) > 0)
    if key[0] in "SNV":
        assert row["end"] == "complete" and 149500 <= int(row["ticks"]) <= 150500
        expected = (lab / "build-r35/phrases.bin").read_bytes()
        if key[0] == "S":
            expected = expected[160 * 216 : 320 * 216]
            assert n == 100 and len(times) == n * 72
            result = {
                k: round(median(v) / 150, 2)
                for k, v in zip(stages, columns(times, "<18I"))
            }
        else:
            assert n == 4 * 160 and len(times) == n * 4
            ticks = columns(times, "<I")[0]
            result = {
                k: round(median(ticks[i * 160 : (i + 1) * 160]) / 150, 2)
                for i, k in enumerate(("fm2", "fm1", "fm5", "fm32"))
            }
        assert digest(expected) == row["hash"]
    else:
        assert row["end"] in ("complete", "overrun") and 600 < n <= 3300
        assert int(key[0]) == int(row["root"]) and int(key[2:]) == int(row["voices"])
        assert (n == 3300) == (row["end"] == "complete") and len(times) == n * 8
        data = subprocess.check_output(
            [out / "reference", key[2:], str(int(key[0]) % 4)]
        )
        assert len(data) == 211200 and not any(data[: 600 * 64])
        assert digest(data[: n * 64], True) == row["hash"]
        expected = data[600 * 64 : n * 64]
        jobs, _lag, render, _mix = columns(times, "<4H")
        assert min(jobs) > 0 and max(render) <= max(jobs)
        result = {
            "peak": max(jobs),
            "slow": sum(x > 666 for x in jobs),
            "late": int(row["late"]),
            "p99": sorted(jobs)[n * 99 // 100],
            "stack": int(row["stack"]),
        }
    assert len(expected) == int(row["pcm"])
    if pcm is not None:
        assert pcm == expected
    assert hashlib.sha256(expected).hexdigest() == row["sha256"]
    return result


def csv_bytes(rows):
    f = io.StringIO()
    fields = list(dict.fromkeys(k for row in rows for k in row))
    writer = csv.DictWriter(f, fieldnames=fields, lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    return f.getvalue().encode()


def save():
    records = []
    traces = bytearray()
    for profile, folder in (("r36", out), ("r36p", lab / "build-r36-pinned")):
        for path in sorted((folder / "takes").glob("*.json")):
            row = json.loads(path.read_text())
            row.setdefault("image", profile)
            assert row["image"] == profile
            records.append(row)
            traces += path.with_suffix(".bin").read_bytes()
    assert len(records) == 66
    (here / "records.csv").write_bytes(csv_bytes(records))
    with (
        (here / "timing.bin.gz").open("wb") as target,
        gzip.GzipFile(fileobj=target, mode="wb", mtime=0, filename="") as f,
    ):
        f.write(traces)


def stats(profile, bus, name, values):
    ticks = sorted(values)

    def us(v):
        return round(v / 150, 3)

    return {
        "image": profile,
        "bus": bus,
        "stage": name,
        "blocks": len(values),
        "medianUs": us(median(ticks)),
        "p99Us": us(ticks[(len(ticks) * 99 - 1) // 100]),
        "maxUs": us(ticks[-1]),
        "over": sum(v > 100000 for v in ticks),
    }


def replay(write):
    records = list(csv.DictReader((here / "records.csv").read_text().splitlines()))
    timings = gzip.decompress((here / "timing.bin.gz").read_bytes())
    grouped = {}
    jobs = []
    offset = 0
    setup = 0
    single = 0
    job_count = 0
    pcm_sum = 0
    for row in records:
        n = int(row["trace"])
        data = timings[offset : offset + n]
        offset += n
        record = validate(row, data)
        name = row["image"]
        key = row["key"]
        bus = row["bus"]
        if key[0] == "S":
            setup += int(row["n"])
            for part, cost in zip(stages, columns(data, "<18I")):
                grouped.setdefault((name, bus, part), []).extend(cost)
        elif key[0] in "NV":
            single += int(row["n"])
            times = columns(data, "<I")[0]
            for j, algo in enumerate(("FM2", "FM1", "FM5", "FM32")):
                grouped.setdefault((name, bus, key[0] + algo), []).extend(
                    times[j * 160 : j * 160 + 160]
                )
        else:
            assert int(row["peak"]) == int(row["voices"])
            count = int(row["n"])
            job_count += count
            pcm_sum += int(row["pcm"]) // 2
            work, lag, synth, mix = columns(data, "<4H")
            jobs.append(
                {
                    "image": name,
                    "time": row["time"],
                    "bus": bus,
                    "algorithm": "FM1" if int(key[0]) % 4 else "FM2",
                    "path": "VM" if int(key[0]) >= 4 else "native",
                    "voices": int(row["voices"]),
                    "blocks": count,
                    "end": row["end"],
                    "peakUs": max(work),
                    "p99Us": sorted(work)[(len(work) * 99 - 1) // 100],
                    "maxSynthUs": max(synth),
                    "maxMixUs": max(mix),
                    "maxLagUs": max(lag),
                    "slow": record["slow"],
                    "late": record["late"],
                    "stackB": int(row["stack"]),
                    "hash": row["hash"],
                }
            )
    assert len(records) == 66 and len(timings) == offset
    assert len(grouped) == 2 * 4 * (len(stages) + 8)
    summary = [stats(*k, grouped[k]) for k in sorted(grouped)]
    for name, rows in [("stages", summary), ("jobs", jobs)]:
        path = here / (name + ".csv")
        if write:
            path.write_bytes(csv_bytes(rows))
        assert csv_bytes(rows) == path.read_bytes()
    print(
        len(records),
        "takes",
        setup,
        "setup runs",
        single,
        "individual voice blocks",
        len(jobs),
        "scores",
        job_count,
        "jobs",
        pcm_sum,
        "PCM16 samples verified",
    )
    print("Both read streams enabled, median and worst in us")
    for item in summary:
        if item["bus"] == "3":
            print(item["image"], item["stage"], item["medianUs"], item["maxUs"])
    for item in jobs:
        if item["image"] == "r36" and item["bus"] == "3":
            print(
                item["path"],
                item["algorithm"],
                item["voices"],
                item["peakUs"],
                item["slow"],
                item["late"],
                item["end"],
            )


if __name__ == "__main__":
    assert __debug__ and sys.argv[1:] in ([], ["--save"])
    if sys.argv[1:]:
        save()
    replay(bool(sys.argv[1:]))
