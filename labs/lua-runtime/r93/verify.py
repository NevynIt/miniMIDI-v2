"""Cross-check the output against the original R75 observations and R48 samples."""

import csv
import struct
from pathlib import Path

build = Path("build-r93")
reference = build / "patch/build-r75"


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f))


def digest(h, x):
    return ((h ^ (x & 65535)) * 16777619) & 0xFFFFFFFF


def describe(n):
    return (
        "TDM" if n & 1 else "USB",
        int(bool(n & 2)),
        int(bool(n & 4)),
        int(bool(n & 8)),
    )


rows = read(build / "trace.csv")
cases = {
    "clean": ((11, 2), (11, 4)),
    "bed-first": ((11, 3), (3, 5)),
    "studio": ((13, 4), (1, 6)),
    "same-slot": ((10, 3), (10, 4)),
    "failed": ((10, 1), (14, 2)),
    "retry": ((11, 2), (11, 4)),
    "stale": ((11, 2), (11, 4)),
}
assert {r["case"] for r in rows} == set(cases)
raw = (reference / "stale.s16le").read_bytes()
windows = read(build / "patch/r75/results/windows.csv")
report = []
for name, expected in cases.items():
    for pad, (final, revision) in zip(["snapshot", "macro"], expected, strict=True):
        trace = {
            int(r["slot"]): r for r in rows if r["case"] == name and r["pad"] == pad
        }
        last = trace[2271]
        assert int(last["graph"]) == final and int(last["revision"]) == revision
        assert int(last["rejected"]) == int(name in ("failed", "retry"))
        assert [int(trace[t]["gates"]) for t in (2160, 2210, 2240)] == [3, 2, 0]
        if name == "studio":
            assert trace[2199]["reply"] == "lost" and trace[2199]["peer_rev"] == "3"
            assert trace[2200]["reply"] == "read" and trace[2200]["peer_rev"] == "4"
            assert (
                trace[2200]["studio_result"] == "idle"
                and trace[2200]["peer"] == trace[2199]["graph"]
            )
        if name == "same-slot":
            assert int(last["gen_1"]) == (3 if pad == "snapshot" else 1)
        if name == "failed" or name == "retry":
            failed = trace[2197 if pad == "snapshot" else 2201]
            assert (
                failed["pad_result"] == "rejected"
                and failed["prior"] == failed["graph"]
            )
            assert failed["prior_rev"] == failed["revision"]
        if name == "stale" and pad == "snapshot":
            hits = 0
            for w in windows:
                t = int(w["slot"])
                if w["case"] != "stale" or t >= 2272:
                    continue
                hits += 1
                for field in (
                    "revision",
                    "frame",
                    "gen_1",
                    "gates",
                    "down",
                    "attacks",
                    "releases",
                    "stale",
                    "duplicates",
                    "routed",
                    "dry_first",
                    "drive_first",
                ):
                    assert w[field] == trace[t][field], (t, field)
                assert w["mix_first"] == trace[t]["main_first"]
            assert hits == 11
        cue_frames = changes = 0
        main = cue = dry = 2166136261
        for t in range(2144, 2272):
            if t in trace:
                row = trace[t]
                graph = int(row["graph"])
                changes += int(row["revision"] != row["prior_rev"])
            for i in range(32):
                base, _, _, keys = struct.unpack_from("<hhhh", raw, (32 * t + i) * 8)
                dry = digest(dry, keys)
                main = digest(
                    main, (base if graph & 8 else 0) + (keys if graph & 2 else 0)
                )
                cue = digest(cue, keys if graph & 4 else 0)
                cue_frames += int(bool(graph & 4))
            if t in trace:
                assert [f"{v:08x}" for v in (main, cue, dry)] == [
                    row[f] for f in ("main_fnv", "cue_fnv", "dry_fnv")
                ], (name, pad, t)
        assert changes == revision
        if name == "clean":
            assert cue_frames == (256 if pad == "macro" else 0)
        report.append(
            [
                name,
                pad,
                *describe(final),
                revision,
                cue_frames,
                last["attacks"],
                last["releases"],
                last["rejected"],
                last["stale"],
                last["duplicates"],
                last["main_fnv"],
                last["cue_fnv"],
            ]
        )
with (build / "matrix.csv").open("w") as f:
    writer = csv.writer(f, lineterminator="\n")
    writer.writerow(
        [
            "case",
            "pad",
            "link",
            "keys_to_main",
            "keys_to_cue",
            "bed_to_main",
            "revision",
            "cue_open_frames",
            "attacks",
            "releases",
            "rejected",
            "stale",
            "duplicates",
            "main_fnv",
            "cue_fnv",
        ]
    )
    writer.writerows(report)
text = (build / "source.lua").read_text()
snapshot, macro = text.split("}\n", 1)
(build / "snapshot.lua").write_text(snapshot + "}\n")
(build / "macro.lua").write_text(macro)
print("14 passes, 11 R75 checkpoints, 57,344 digital frames and applied graphs agree")
