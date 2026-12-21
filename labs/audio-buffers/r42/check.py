"""Recompute the evidence from the raw transcripts and pinned inputs, offline."""

from pathlib import Path
from statistics import median
import hashlib
import json
import re
import sys

here = Path(__file__).resolve().parent
result = here / "results"
build = here.parent / "build/r42"
up = build / "up"
digest = "83d4320aabc4bf722ee8baa492a3e69e204ccc6e4629f473ac4afe80848e0934"
old = "01aea396b79d0cb863e56dc20926253553292731f00f8954017e980bd05a6c87"
sha = lambda b: hashlib.sha256(b).hexdigest()


def extract(mode):
    log = (result / f"{mode}.txt").read_text()
    assert log.rstrip().endswith("released silent " + mode)
    assert log.count("GP4..9 OE clear") == 6
    assert (
        log.count(
            "49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True"
        )
        == 6
    )
    assert log.count("MOVING True APC flagged True Counts 2 1 1 1 1") == 2
    assert log.splitlines()[-2].split()[1:6] == ["idle", "slot", "0", "bridges", "off"]
    assert log.count("probe-hub-workbench.uf2 verified slot=") == 3
    assert log.count("BEGIN A UART only") == log.count("END A UART only") == 1
    transaction = log.split("BEGIN A UART only")[1].split("END A UART only")[0]
    assert "SWD" not in transaction and "slot=" not in transaction
    for i, role in enumerate("ABC", 1):
        provision = (build / f"{mode}-{role}.bin").read_bytes()
        assert f"{mode}-{role}.bin {sha(provision)}" in log
        assert f"{mode}-{role}.bin verified slot={i}" in log
        expected = bytearray(provision)
        if i == 2:
            if mode == "control":
                expected[36864:40960] = (up / "r40/results/voice2.bin").read_bytes()
                tags = [64, 255, 255, 255] * 3 + [64, 34, 68, 255, 64, 17, 68, 136]
            else:
                tags = [65, 81, 115, 66, 82, 100]
            expected[40960 : 40960 + len(tags) * 256] = b"".join(
                bytes([t]) * 256 for t in tags
            )
        tag = "exact flash" if mode == "control" else "verified base and markers"
        assert f"{tag} {i} {sha(expected)}" in log
    rows = []
    for line in transaction.splitlines():
        if not line.startswith("TDM "):
            continue
        header, c, tail = line.split("|")
        _, cmd, seq, role, attempt, sent, bwords, cwords, b = header.split(" ", 8)
        out, elapsed, fault, loop, ready = map(int, tail.split())
        assert 0 < out < elapsed and loop == ready == 1
        assert int(role) == (1 if cmd.startswith("B") else 2)
        assert sent == bwords == cwords
        rows.append(
            dict(
                command=cmd,
                seq=int(seq[1:]),
                attempt=int(attempt),
                words=int(sent),
                b=b,
                c=c,
                dataUs=out,
                totalUs=elapsed,
                fault=fault,
            )
        )
    return log, transaction, rows


def control():
    _, s, rows = extract("control")
    assert len(rows) == 69
    assert [r["fault"] for r in rows if r["fault"]] == [6, 6, 6, 1, 2, 3, 4, 5, 5]
    assert s.count("REJECT PEER") == 4 and "BX4 b'EXHAUSTED 3" in s
    assert "BOOT BSTALL ROLLBACK_WDT" in s and "BOOT BRESET CONFIRMED" in s
    assert s.count("BNOTE b'1 60 654") == 2
    assert "BBEGIN b'1 LOCKED" in s
    assert len([r for r in rows if r["attempt"] > 1]) == 8
    for idx, r in enumerate(rows):
        f = r["fault"]
        assert r["words"] == {1: 168, 4: 29}.get(f, 176)
        if 1 <= f <= 4:
            assert r["b"] == r["c"] == ["MISSING", "FRAME", "CRC", "CUT"][f - 1]
            nxt = rows[idx + 1]
            assert (nxt["seq"], nxt["attempt"], nxt["b"]) == (r["seq"], 2, "ACK")
        elif not idx:
            assert (r["b"], r["c"]) == ("SKIP", "REJECT PEER")
        else:
            assert r["c"] == "SEEN"
            if r["attempt"] > 1:
                assert r["seq"] == rows[idx - 1]["seq"]
    assert [r["b"] for r in rows if r["command"] == "BX4"] == ["ACK", "DUP", "DUP"]
    assert [r["b"] for r in rows if r["command"] == "BLf"] == [
        "VERIFIED",
        "VERIFIED DUP",
    ]
    return rows


if __name__ == "__main__" and sys.argv[1:] == ["control"]:
    print("Control verified", len(control()))
    sys.exit()


def full():
    log, s, rows = extract("full")
    assert re.findall("B window 1458176 (\\w+)", log) == [old, digest, old]
    assert "matched all 1458176 candidate bytes" in log
    assert len(rows) == 358 and len(set(r["seq"] for r in rows)) == 358
    assert all(
        r["words"] == 1368 and r["fault"] == 0 and r["attempt"] == 1 for r in rows
    )
    assert rows[0]["command"] == "CD000" and (rows[0]["b"], rows[0]["c"]) == (
        "SKIP",
        "REJECT PEER",
    )
    assert all(r["c"] == "SEEN" for r in rows[1:])
    assert (rows[353]["b"], rows[353]["command"]) == ("DENIED", "BD352")
    acks = [r for r in rows if r["b"] == "ACK"]
    assert [r["command"] for r in acks] == [f"BD{i:03}" for i in range(356)]
    times = [
        (float(t), c, float(ms), response)
        for t, c, ms, response in re.findall(
            r"^(\d+\.\d+) (\w+) (\d+\.\d+) (.+)$", s, re.M
        )
    ]
    a = [(c, ms) for t, c, ms, v in times if v == "ACK"]
    assert [c for c, ms in a] == [r["command"] for r in acks]
    phases = [
        (c, v)
        for t, c, ms, v in times
        if c not in ("CS", "ID") and v not in ("ACK", "NO WRITE", "NO REPLY")
    ]
    b = "B 50447350C057631C "
    mix = [("BM", "MIX 6b8e2237"), ("BN", "MIX 604f4e8d")]
    assert phases == [(c, "REJECT PEER") for c in ("CB", "CD000", "CF")] + [
        ("BS", b + "ORIGINAL"),
        ("BB", "READY"),
        ("BR", "SENT"),
        ("BS", b + "ORIGINAL"),
        ("BD352", "DENIED"),
        ("BP", "RESUMED 352"),
        ("BH", "VERIFIED"),
        ("BF", "SENT"),
        ("BS", b + "ROLLBACK_WDT"),
        ("BH", "VERIFIED"),
        ("BG", "SENT"),
        ("BS", b + "SAMPLER CONFIRMED"),
    ] + mix + [("BR", "SENT"), ("BS", b + "SAMPLER CONFIRMED")] + mix + [
        ("BB", "LOCKED")
    ]
    witness = sum(
        c == "CS" and v == "C 5044187858B16B0C WITNESS" for t, c, ms, v in times
    )
    assert witness == 29
    assert all(c == "BS" for t, c, ms, v in times if v in ("NO WRITE", "NO REPLY"))
    boots = re.findall(r"^BOOT (.+) ([\d.]+) ms (\d+) misses$", s, re.M)
    assert len(boots) == 4
    missed = [int(v[2]) for v in boots]
    assert sum(missed) == sum(v in ("NO WRITE", "NO REPLY") for t, c, ms, v in times)
    send = re.findall(r"^TRANSFER (\d+) (\d+) ([\d.]+) ms$", s, re.M)
    assert [(int(lo), int(hi)) for lo, hi, _ in send] == [(0, 352), (352, 356)]
    body = (up / "r41/full/results/candidate.bin").read_bytes()
    assert len(body) == 1458176 and sha(body) == digest
    assert body[16384:] == (build / "bank.bin").read_bytes()
    occupied = json.loads((result / "occupancy.json").read_text())
    assert occupied["sha256"] == old
    nonblank = {
        i for low, high in occupied["nonblankInclusive"] for i in range(low, high + 1)
    }
    assert len(nonblank) == 213
    sectorMs = [v[1] for v in a]
    timing = dict(
        bytes=len(body),
        sha256=digest,
        witness=witness,
        retries=len(rows) - 358,
        firstVerifiedMs=next(t for t, c, ms, v in times if v == "VERIFIED"),
        firstConfirmedMs=next(
            t for t, c, ms, v in times if v == b + "SAMPLER CONFIRMED"
        ),
        bootMs=[float(v[1]) for v in boots],
        missedStatusPolls=missed,
        sendMs=[float(v[2]) for v in send],
        hashMs=[ms for t, c, ms, v in times if c == "BH"],
        resumeMs=next(ms for t, c, ms, v in times if c == "BP"),
        deniedMs=next(ms for t, c, ms, v in times if v == "DENIED"),
        sectorMs=sectorMs,
        dataUs=[r["dataUs"] for r in acks],
        receiptUs=[r["totalUs"] for r in acks],
        acceptedFrames=sum(r["words"] // 8 for r in acks),
        allRequestFrames=sum(r["words"] // 8 for r in rows),
        receiptFrameTimes=len(rows) * 2,
        missedFrames=171 * len(rows) - sum(r["words"] // 8 for r in rows),
        staging=occupied,
    )
    assert all(r["totalUs"] / 1000 <= ms for r, ms in zip(acks, sectorMs))
    return timing, nonblank


def report():
    control_rows = control()
    timing, nonblank = full()
    results = {"R42": timing}
    for name, file in [("R41", "r41/full"), ("R73", "r73")]:
        d = json.loads((up / file / "results/times.json").read_text())
        assert (
            d["sha256"] == digest
            and len(d["sectorMs"]) == 356
            and d["bytes"] == timing["bytes"]
        )
        results[name] = d
    total = sum(timing["sendMs"])
    for name, d in results.items():
        seconds = sum(d["sendMs"]) / 1000
        print(
            name,
            seconds,
            "s",
            round(1424 / seconds, 2),
            "KiB/s",
            round(1000 * seconds / total, 3),
            "x",
        )
        for label, idx in [
            ("nonblank", nonblank),
            ("blank", set(range(356)) - nonblank),
        ]:
            times = [d["sectorMs"][i] for i in idx]
            print(label, len(times), min(times), median(times), max(times))
    print(
        "ms breakdown",
        sum(timing["dataUs"]) / 1000,
        (sum(timing["receiptUs"]) - sum(timing["dataUs"])) / 1000,
        round(total - sum(timing["receiptUs"]) / 1000, 3),
    )
    print(
        "Counts",
        timing["acceptedFrames"],
        timing["allRequestFrames"],
        timing["receiptFrameTimes"],
    )
    for name, d in [
        ("times", timing),
        ("control", control_rows),
        ("references", {k: v for k, v in results.items() if k != "R42"}),
    ]:
        path = result / f"{name}.json"
        data = json.dumps(d, indent=2) + "\n"
        if sys.argv[1:] == ["--write"]:
            path.write_text(data)
        else:
            assert path.read_text() == data, name
    return results


if __name__ == "__main__":
    report()
