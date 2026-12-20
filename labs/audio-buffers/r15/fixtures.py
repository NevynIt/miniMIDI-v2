"""Pin numerical handoffs only. Never open an instrument or audio file."""

import csv
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys

LAB = Path(__file__).resolve().parents[1]
UPSTREAM = LAB.parent / "object-store/r13"
STOP = Path("/tmp/minimidi-watch-20261219/STOP")


def checkpoint():
    try:
        STOP.lstat()
    except FileNotFoundError:
        return
    raise SystemExit("STOP")


def expect(condition, message):
    if not condition:
        raise RuntimeError(message)


def fixtures(work):
    checkpoint()
    # Rebuild R13's two summary tables inside the disposable directory.
    for name in ("replay.py", "test_replay.py", "trace.csv"):
        shutil.copyfile(UPSTREAM / name, work / name)
    expect(
        hashlib.sha256((work / "trace.csv").read_bytes()).hexdigest()
        == "a3fa85bfa80cc931e4976d3f5a2ff654bc39ae77502c30b1a4cc39d48fdbd604",
        "R13 trace changed",
    )
    for name in ("replay.py", "test_replay.py"):
        checkpoint()
        subprocess.run([sys.executable, "-B", name], cwd=work, check=True)
    for name in ("buffers.csv", "latency.csv"):
        expect(
            (work / name).read_bytes() == (UPSTREAM / name).read_bytes(),
            "R13 mismatch " + name,
        )
    groups = {}
    with (work / "trace.csv").open() as f:
        for r in csv.DictReader(f):
            k = r["source"] + "-" + r["streams"]
            group = groups.setdefault(k, [])
            expect(
                len(group) == int(r["request"]) and 0 < int(r["us"]) <= 7037,
                "R13 request",
            )
            group.append(int(r["us"]))
    expect(
        len(groups) == 10 and all(len(v) == 1024 for v in groups.values()),
        "incomplete R13",
    )
    r05 = LAB.parent / "dsp-vm/r05/results/trace.csv"
    expect(
        hashlib.sha256(r05.read_bytes()).hexdigest()
        == "57b7c15c4a05478fa71c18a7cc6e9edf93b877b9897be1f1d4241d255ccafafa",
        "R05 trace changed",
    )
    with r05.open() as f:
        moves = [
            (int(r["frame"]), int(r["feedback"]))
            for r in csv.DictReader(f)
            if r["board"] == "A"
            and r["run"] == "takeover"
            and r["input"] in ("Sweep", "Knob")
        ]
    expect(len(moves) == 11 and moves[3] == (308417, 1909), "R05 takeover")
    with (work / "fixtures.hpp").open("w") as f:
        f.write('#pragma once\n#include "tape.hpp"\nnamespace tape {\n')
        f.write(
            "constexpr Controls curve{{"
            + ",".join("{%d,%d}" % x for x in moves)
            + "}};\n"
        )
        f.write("#ifndef TAPE_CORE_ONLY\n")
        f.write(
            "struct Trace { const char *name; std::vector<Word> us; };\nconst Trace traces[] = {\n"
        )
        for k, values in groups.items():
            f.write('{"' + k + '",{' + ",".join(map(str, values)) + "}},\n")
        f.write("};\n#endif\n}\n")
    print(
        "R13 reproduced both tables from 10240 reads. R05 takeover has 11 moves.",
        flush=True,
    )
