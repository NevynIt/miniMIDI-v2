"""Capacity and service envelopes. Numbers below describe explicit models."""

import csv
from collections import defaultdict
from fixtures import expect


def summarize(work):
    times = defaultdict(list)
    with (work / "trace.csv").open() as f:
        for r in csv.DictReader(f):
            times[r["source"] + "-" + r["streams"]].append(int(r["us"]))
    heads = {"forward": 1, "reverse": 2, "double": 3}
    groups = defaultdict(list)
    with (work / "sweep.csv").open() as f:
        for r in csv.DictReader(f):
            key = (
                r["case"],
                r["head"],
                int(r["depth"]),
                int(r["write_us"]),
                int(r["stall_us"]),
                int(r["read_extra_us"]),
            )
            groups[key].append(r)
    with (work / "envelope.csv").open("w") as f:
        out = csv.writer(f, lineterminator="\n")
        out.writerow(
            "case head depth write_us stall_us read_extra_us clean_of_10 mean_fits_of_10 worst_service_mean_us max_misses max_drops longest_fault_ms".split()
        )
        for key, rows in groups.items():
            case, head, depth, write, stall, extra = key
            expect(
                {r["trace"] for r in rows} == set(times) and len(rows) == 10,
                "missing read series",
            )
            demand = [
                (sum(v) / len(v) + extra) * heads[head] + write for v in times.values()
            ]
            out.writerow(
                [
                    *key,
                    sum(int(r["first_fault_window"]) < 0 for r in rows),
                    sum(t <= 10000 for t in demand),
                    round(max(demand), 2),
                    max(int(r["miss_main"]) + int(r["miss_moving"]) for r in rows),
                    max(int(r["dropped"]) for r in rows),
                    10 * max(int(r["longest_windows"]) for r in rows),
                ]
            )
    with (work / "space.csv").open("w") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow(
            "head depth read_slots write_slots queue_bytes work_bytes subtotal_bytes budget64K budget256K file_Bps resident_Bps resident_copy_us_at_20MBps".split()
        )
        # Request and Write include the entire page. The remaining fields
        # are six PCM pages, the eleven control points and the CRC table.
        for head, width in heads.items():
            for d in [2, 4, 8, 16, 32]:
                queues = d * (width * 2060 + 2052)
                work_bytes = 11520 + 88 + 1024
                total = queues + work_bytes
                w.writerow(
                    [
                        head,
                        d,
                        d * width,
                        d,
                        queues,
                        work_bytes,
                        total,
                        int(total <= 64 * 1024),
                        int(total <= 256 * 1024),
                        204800 * (1 + width),
                        192000 * (1 + width),
                        96 * (1 + width),
                    ]
                )
