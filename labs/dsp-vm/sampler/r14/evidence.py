"""Extract only counters. Validate the public evidence without any source files."""

import argparse
import csv
import re
from pathlib import Path

OUT = Path(__file__).parent / "results"


def collect(folder):
    OUT.mkdir(exist_ok=True)
    records, checks = [], []
    for name in ("session", "aligned"):
        log = (folder / (name + ".log")).read_text().splitlines()
        assert log[-1].startswith("Released ")
        assert (
            sum(line.startswith("ready files=19 zones=127 extents=25 ") for line in log)
            == 2
        )
        assert "matched ranges=381" in log
        checks.append(name)
        for line in log:
            if line.startswith(
                (
                    "SRAM ",
                    "mount=0 ",
                    "Matched private CID ",
                    "ready files=",
                    "matched ranges=",
                    "sectors=",
                    "Verifying all originals",
                    "UID, SRAM",
                    "Previous MPU",
                    "OK VERSION",
                    "OK SELFTEST",
                    "OK PINS",
                    "slot=",
                    "heartbeat ",
                    "verified ",
                    "{'devices':",
                    "OK STATUS",
                    "OK DIAG",
                    "Released ",
                )
            ):
                assert "cid=" not in line and "miniMIDI/" not in line
                checks.append(line)
            if not line.startswith("take "):
                continue
            trial, stats = line.split(" armed ")
            _, piece, keys, blocks, rolling, share, wet, reference = trial.split()
            arm, run = stats.split(" render ")
            a = dict(pair.split("=") for pair in arm.split())
            assert a.pop("rolling") == rolling
            split = a.pop("split", "0")
            fields = dict(pair.split("=") for pair in run.split())
            assert all(
                re.fullmatch(r"[a-zA-Z]+", k) and re.fullmatch(r"[0-9a-f]+", v)
                for k, v in (a | fields).items()
            )
            records.append(
                dict(
                    session=name,
                    piece=piece,
                    keys=keys,
                    blocks=blocks,
                    rolling=rolling,
                    share=share,
                    wet=wet,
                    reference=reference,
                    split=split,
                    **{"arm_" + k: v for k, v in a.items()},
                    **fields,
                )
            )
    with (OUT / "rp2040.csv").open("w") as f:
        writer = csv.DictWriter(f, fieldnames=records[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)
    (OUT / "handback.txt").write_text("\n".join(checks) + "\n")
    (OUT / "model.csv").write_bytes((folder / "model.csv").read_bytes())


def rows(path):
    with (OUT / path).open() as f:
        return [
            {
                k: int(v) if k not in ("session", "piece", "source", "pcm") else v
                for k, v in row.items()
            }
            for row in csv.DictReader(f)
        ]


def validate():
    measured = rows("rp2040.csv")
    model = rows("model.csv")
    assert len(model) == 1056 and len(measured) == 58
    assert {(r["source"], r["streams"]) for r in model} == {
        (source, n) for source in ("sf2", "wav") for n in (0, 1, 2, 4, 8)
    }
    assert {r["session"] for r in measured} == {"session", "aligned"}
    for r in measured:
        assert r["arm_bytes"] + 2048 * r["rolling"] <= 56 * 2048
        assert r["arm_attacks"] == (89 if r["share"] else 127)
        assert r["arm_compact"] == 1 and r["pcmBlock"] >= 1
        assert bool(r["missing"]) == bool(r["gaps"]) == bool(r["at"])
        assert r["at"] <= r["blocks"] and r["firstLate"] <= r["blocks"]
        assert bool(r["firstLate"]) == bool(r["late"])
        if r["piece"] == "organ":
            assert r["pages"] == r["sectors"] == r["gaps"] == 0 and r["wrap"]
        if r["piece"] == "change":
            assert r["attacks"] == r["releases"] == r["regions"] == 8
    for r in model:
        assert r["pinned"] <= r["ext_used"] <= 4032
        assert bool(r["pinned"]) == bool(r["copy_us"])
        assert bool(r["missing"]) == bool(r["gaps"]) == bool(r["first_block"])
        if r["piece"] == "organ":
            assert r["sd"] == r["hits"] == r["gaps"] == 0
        if r["piece"] == "layers" and r["copy_us"] and r["pass"] == 2:
            assert r["sd"] == 0 and r["gaps"] == 0
    by_score = {}
    for r in measured:
        if r["late"] or r["gaps"]:
            continue
        key = (r["piece"], r["keys"], r["blocks"], r["wet"])
        assert by_score.setdefault(key, r["pcm"]) == r["pcm"], key
    assert by_score["change", 1, 2100, 1] != by_score["change", 1, 2100, 0]
    # Each successful comparison must include a timed direct read and a
    # matching independently sought reference for exactly the same score.
    reference_keys = {
        (r["piece"], r["keys"], r["blocks"]) for r in measured if r["reference"]
    }
    assert reference_keys == {
        ("stereo", 3, 3000),
        ("layers", 4, 6000),
        ("change", 1, 2100),
        ("loose", 3, 3000),
    }
    for piece, keys, blocks in reference_keys:
        matches = [
            r
            for r in measured
            if (r["piece"], r["keys"], r["blocks"]) == (piece, keys, blocks)
            and r["wet"]
            and (r["reference"] or r["rolling"] == 17)
        ]
        assert len(matches) >= 2 and len({r["pcm"] for r in matches}) == 1
        assert all(
            not (r["gaps"] or r["late"] or r["steals"] or r["clips"]) for r in matches
        )
    assert {
        (r["piece"], r["at"]) for r in measured if r["rolling"] == 17 and r["gaps"]
    } == {("loose", 6), ("stereo", 6)}
    checks = (OUT / "handback.txt").read_text()
    assert checks.count("Released ") == 2 and checks.count("matched ranges=381") == 2
    assert (
        checks.count("failures=0 ") == 6 and checks.count("GP18-20 and PIO idle") == 12
    )
    assert checks.count("oe=00000000 pulls=00000000") >= 4
    for section in checks.split("Released ")[:2]:
        end = section.rsplit("slot=1 role=A", 1)[-1]
        assert end.count("49152 bytes, GP18-20 and PIO idle") == 3
        assert "OK STATUS slot=0 active=0" in end and "queued=0 pending=0" in end
        assert end.count("enabled=0 baud=") == 3 and "oe=00000000 pulls=00000000" in end
        beats = re.findall(r"heartbeat (\d+) (\d+)", end)
        assert len(beats) == 3 and all(a != b for a, b in beats)
    print(
        len(measured),
        "board renders,",
        len(model),
        "model runs and both silent handbacks verified",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--collect", type=Path)
    opt = parser.parse_args()
    if opt.collect:
        collect(opt.collect)
    validate()
