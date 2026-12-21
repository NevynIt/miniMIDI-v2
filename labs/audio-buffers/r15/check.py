"""Reproduce the offline tape experiment with a disposable workspace."""

import argparse
import csv
import os
from pathlib import Path
import shutil
import signal
import subprocess
import tempfile

from budget import summarize
from report import document
from fixtures import checkpoint, expect, fixtures, LAB

HERE = LAB / "r15"
BUILD = LAB / "build/r15"
RESULTS = HERE / "results"
FULL = ("takes.csv", "timing.csv", "events.csv", "seams.csv", "probes.csv")
REPORTS = (*FULL, "sweep.csv", "envelope.csv", "space.csv", "tape.html")
WARNING_FLAGS = ["-std=c++17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
BUDGET = 256 << 20


def run(cmd, cwd, quiet=False):
    checkpoint()
    # Give a stopped compile or test no background descendants.
    env = dict(os.environ, TMPDIR=str(cwd), PYTHONDONTWRITEBYTECODE="1")
    with subprocess.Popen(
        cmd,
        cwd=cwd,
        env=env,
        start_new_session=True,
        stdout=subprocess.DEVNULL if quiet else None,
    ) as proc:
        try:
            while True:
                checkpoint()
                try:
                    code = proc.wait(timeout=0.1)
                    break
                except subprocess.TimeoutExpired:
                    pass
        except BaseException:
            if proc.poll() is None:
                os.killpg(proc.pid, signal.SIGTERM)
                try:
                    proc.wait(timeout=1)
                except subprocess.TimeoutExpired:
                    os.killpg(proc.pid, signal.SIGKILL)
            raise
    expect(code == 0, f"{cmd[0]} exited {code}")
    checkpoint()


def rows(d, name):
    with (d / name).open() as f:
        return list(csv.DictReader(f))


def verify(d):
    t = {r["case"]: r for r in rows(d, "takes.csv")}
    clocks = {r["case"]: r for r in rows(d, "timing.csv")}
    events = rows(d, "events.csv")
    probes = rows(d, "probes.csv")
    seams = rows(d, "seams.csv")
    expect(len(t) == 15 and len(clocks) == 12, "missing take")
    expect(
        sum(int(x["rendered_frames"]) for x in t.values()) == 139228800, "short PCM run"
    )
    for case, data in t.items():
        bad = case in ("bit-flip", "stale-page", "loop-stall", "stall-250")
        expect((int(data["wrong_out_frames"]) > 0) == bad, case + " monitor")
        expect((int(data["final_bad_pages"]) > 0) == bad, case + " readback")
        if not bad:
            expect(
                all(
                    int(data[x]) == 0
                    for x in (
                        "peak_error",
                        "max_excess_jump",
                        "wrong_record_frames",
                        "wrong_main_frames",
                        "wrong_moving_frames",
                    )
                ),
                case + " mismatch",
            )
        if case.startswith("loop-"):
            expect(
                int(data["tape_frames"]) == 14400000
                and int(data["writer_wraps"]) == 2
                and int(data["overlaps"]) == 4,
                case + " five-minute crossing",
            )
        if case in clocks:
            c = clocks[case]
            ev = [r for r in events if r["case"] == case]
            expect(
                sum(int(r["different_frames"]) for r in ev)
                == int(data["wrong_out_frames"]),
                case + " differences",
            )
            expect(
                int(c["windows"]) == int(c["write_ops"]) + int(c["dropped"]),
                case + " writes",
            )
            expect(int(c["write_high_pages"]) <= int(c["depth"]), case + " queue")
            for column, mask in (
                ("bad_crc", "bad_crc_mask"),
                ("stale", "stale_mask"),
                ("dropped", "write_drop"),
            ):
                expect(
                    sum(int(r[mask]).bit_count() for r in ev) == int(c[column]),
                    case + " " + column,
                )
            expect(
                sum(int(r["miss_mask"]).bit_count() for r in ev)
                == int(c["miss_main"]) + int(c["miss_moving"]),
                case + " missing",
            )
            expect((int(c["first_fault_window"]) >= 0) == bad, case + " faults")
        seam = [r for r in seams if r["case"] == case]
        expect(
            max(int(r["max_error"]) for r in seam) == int(data["max_excess_jump"]),
            case + " seam",
        )
    expect(
        t["loop-reverse"]["out_crc32"] == t["loop-deep"]["out_crc32"],
        "long stall recovery",
    )
    expect(
        t["stall-50"]["out_crc32"] == t["deep-250"]["out_crc32"], "short stall recovery"
    )
    expect(int(t["loop-double"]["moving_wraps"]) == 4, "fast head")
    expect(int(t["loop-reverse"]["saturated_frames"]) > 0, "hot overdub")
    echo = {int(r["frame"]): r for r in probes if r["case"] == "file-echo"}
    for i, stereo in enumerate([(0, 0), (12000, -8000), (5040, -3360), (2116, -1411)]):
        r = echo[i * 1440000]
        expect(
            (int(r["old_l"]), int(r["old_r"])) == stereo, "echo distance or feedback"
        )
    expect(
        [int(echo[i]["record_l"]) for i in [1748416, 1748417]] == [1510, 469],
        "R05 sample timing",
    )
    c = clocks["loop-stall"]
    expect(
        [
            int(c[x])
            for x in [
                "first_fault_window",
                "miss_main",
                "miss_moving",
                "dropped",
                "stale",
            ]
        ]
        == [30000, 18, 19, 18, 36],
        "long stall",
    )
    sweep = rows(d, "sweep.csv")
    expect(
        len(sweep) == 1650 and len(set(r["trace"] for r in sweep)) == 10,
        "sweep coverage",
    )
    for r in sweep:
        expect(
            int(r["read_ops"]) >= 1024
            and int(r["write_ops"]) + int(r["dropped"])
            == (60100 if r["case"] in ("soak", "long-tape") else 6100),
            "sweep accounting",
        )
        if r["case"] == "pause":
            # The selected pauses fall well to either side of the queue limit.
            expect(
                (int(r["first_fault_window"]) < 0)
                == (int(r["stall_us"]) < int(r["depth"]) * 10000),
                "stall boundary",
            )
    for h, passes, fails in (
        ("forward", 8500, 8910),
        ("reverse", 7500, 7810),
        ("double", 6500, 7000),
    ):
        for micros, good in ((passes, True), (fails, False)):
            selected = [
                r
                for r in sweep
                if r["head"] == h
                and r["case"] == "rate"
                and int(r["write_us"]) == micros
            ]
            expect(
                len(selected) == 10
                and all((int(r["first_fault_window"]) < 0) == good for r in selected),
                h + " sustained",
            )
    for label, passes in [("rate", 7), ("soak", 3), ("long-tape", 2)]:
        near = [
            r
            for r in sweep
            if r["head"] == "reverse" and r["case"] == label and r["write_us"] == "7790"
        ]
        expect(
            len(near) == 10
            and sum(int(r["first_fault_window"]) < 0 for r in near) == passes,
            "duration comparison",
        )
    print(
        "Verified 15 PCM tests, 139228800 stereo frames, 1650 schedules and both effects of a late write.",
        flush=True,
    )
    return t


def extended(work, takes):
    includes = ["-I", work, "-I", HERE]
    for cpu in ("cortex-m0plus", "cortex-m33"):
        run(
            [
                "arm-none-eabi-g++",
                *WARNING_FLAGS,
                *includes,
                "-mcpu=" + cpu,
                "-mthumb",
                "-O3",
                "-fno-exceptions",
                "-fno-rtti",
                "-c",
                HERE / "portable.cpp",
                "-o",
                cpu + ".o",
            ],
            work,
        )
        run(["arm-none-eabi-size", cpu + ".o"], work)
    run(
        [
            "em++",
            *WARNING_FLAGS,
            *includes,
            "-O3",
            "-sENVIRONMENT=node",
            "-sSINGLE_FILE=1",
            HERE / "portable.cpp",
            "-o",
            "resident.js",
        ],
        work,
    )
    checkpoint()
    crc = subprocess.check_output(
        ["node", "resident.js"], text=True, cwd=work, timeout=10
    ).splitlines()
    expect(
        crc == [takes[k]["out_crc32"] for k in ("m0", "m33", "file-echo", "stall-50")],
        "WASM mismatch",
    )
    print("Both Arm object checks passed. Four WASM monitor CRCs match.", flush=True)
    san = work / "san"
    san.mkdir()
    run(
        [
            "g++",
            *WARNING_FLAGS,
            *includes,
            "-O1",
            "-g",
            "-fsanitize=address,undefined",
            "-no-pie",
            "-fno-sanitize-recover=all",
            HERE / "run.cpp",
            "-o",
            "sim",
        ],
        san,
    )
    run(["./sim", "--full-only"], san, quiet=True)
    for name in FULL:
        expect(
            (work / name).read_bytes() == (san / name).read_bytes(),
            "sanitizer replay " + name,
        )
    print(
        "ASan/UBSan reproduced all PCM runs, timing, probes, faults and seams.",
        flush=True,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--extended",
        action="store_true",
        help="also compile Arm objects and run WASM and sanitizers",
    )
    parser.add_argument(
        "--record",
        action="store_true",
        help="replace this lab's small numerical result tables",
    )
    args = parser.parse_args()
    checkpoint()
    os.umask(0o077)
    expect(
        BUILD.resolve() == BUILD and RESULTS.resolve() == RESULTS,
        "redirected workspace",
    )
    free = shutil.disk_usage(LAB).free
    print(
        f"Host space available {free} B. Workspace floor {BUDGET} B. One scratch file up to 61440000 B.",
        flush=True,
    )
    expect(free >= BUDGET, "insufficient free space")
    BUILD.mkdir(parents=True, exist_ok=True)
    expect(
        shutil.disk_usage(BUILD).free >= BUDGET
        and BUILD.stat().st_dev == LAB.stat().st_dev,
        "expected local workspace",
    )
    with tempfile.TemporaryDirectory(dir=BUILD, prefix="offline-") as root:
        work = Path(root)
        fixtures(work)
        run(
            [
                "g++",
                *WARNING_FLAGS,
                "-O3",
                "-I",
                work,
                "-I",
                HERE,
                HERE / "run.cpp",
                "-o",
                "sim",
            ],
            work,
        )
        run(["./sim"], work)
        takes = verify(work)
        summarize(work)
        html = document(work)
        expect(
            'id="sound"' in html and "src=" not in html and "<audio" not in html,
            "report must be self-contained",
        )
        (work / "tape.html").write_text(html)
        if args.extended:
            extended(work, takes)
        for name in REPORTS:
            checkpoint()
            data = (work / name).read_bytes()
            expect(0 < len(data) <= 256 * 1024, "oversized report")
            if args.record:
                RESULTS.mkdir(exist_ok=True)
                os.replace(work / name, RESULTS / name)
            else:
                expect(
                    data == (RESULTS / name).read_bytes(), "results changed: " + name
                )
    print(
        "Released disposable files. Numerical results "
        + ("recorded." if args.record else "unchanged.")
    )


if __name__ == "__main__":

    def interrupted(*_):
        raise SystemExit("Stopped")

    signal.signal(signal.SIGTERM, interrupted)
    main()
