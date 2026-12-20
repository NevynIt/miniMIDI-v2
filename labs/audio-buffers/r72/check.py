"""Offline R72 acceptance. No probe imports or hardware calls."""

from collections import Counter
import copy
import gzip
import json
import base64

from analyze import OUT, captures, d, run, synthetic

pairs = {"AB", "BA", "AC", "CA", "BC", "CB"}


def reject_damage():
    for series, meta, raw in captures():
        if meta["image"] == run.IMAGE and meta["command"].endswith("g32"):
            break
    watch = meta["command"][2]
    base = d.inspect(meta, raw)
    assert base["status"] == "decoded" and base["release"] == "unproven"
    for field in ("pos", "left", "stall", "dma", "hash", "clock", "oe", "finish"):
        bad = copy.deepcopy(meta)
        bad["boards"][watch][field] ^= 1
        assert "reason" in d.inspect(bad, raw)

    # A full-length DMA record with a concealed BCLK deletion must fail.
    def erase_clock(samples):
        del samples[5300:5310]
        samples.extend([32] * 10)

    bad = synthetic.adjusted(meta, raw, erase_clock)
    assert "reason" in d.inspect(*bad)
    edge = base["edges"][0]

    def bounce(samples):
        samples[edge["off"] + 4] ^= 1 << d.ABC.index(edge["direction"][0])

    dirty = d.inspect(*synthetic.adjusted(meta, raw, bounce))
    assert dirty["status"] == "inconclusive"
    assert dirty["directions"][edge["direction"]]["min_ns"] is None
    print(
        "Physical decoder rejected eight invalid fields and a dropped BCLK. Rebound suppressed the minimum."
    )


def regression(data, rows):
    assert len(rows) == len({r["id"] for r in rows})
    assert len(data["summary"]["pilot"]["rejected"]) == 3
    assert set(data["summary"]["initial"]["exceptions"]) == {
        "base-sync-reverse/71BC09aligned",
        "base-sync-reverse/71BC12lost",
        "early/71BC15aligned",
    }
    assert set(data["summary"]["later"]["exceptions"]) == {
        "later/71BC09aligned",
        "later/71BC11novote",
    }
    final = [r for r in rows if r["build"] == "revised"]
    assert final and not data["summary"]["revised"]["rejected"]
    for load in (False, True):
        group = [
            r
            for r in final
            if r["loaded"] == load and r["id"].startswith(("final-", "loaded-"))
        ]
        assert Counter((r["pair"], r["mode"]) for r in group) == Counter(
            (pair, mode) for pair in pairs for mode in d.TESTS
        )
    assert len([r for r in final if r["id"].startswith("repair/")]) == 18
    cases = Counter()
    for r in final:
        assert r["samples"] == 32000 and r["release"] == "unproven"
        assert not r["anomalies"], (r["id"], r["anomalies"])
        mode = r["mode"]
        x, y = r["pair"]
        assert r["observer"] not in (x, y) and r["clock"] == "A"
        if mode in ("missed", "interval"):
            assert r["local_multi"] == r["local_wrong"] == 32 and r["opposing"] == 11
            assert r["bit133"]["oe"] == x + y and r["bit133"]["pins"] == {x: 0, y: 1}
        else:
            assert r["local_multi"] == r["local_wrong"] == 0
        if mode == "exact":
            assert r["last_enable"][y] is None and r["bit133"]["oe"] == x
        if mode == "aligned":
            assert not r["local_absent"] and r["bit133"]["oe"] == x
        if mode in ("lost", "novote", "repeat", "invalid", "missing"):
            assert r["local_absent"] == (672 if mode == "missing" else 640)
            assert r["last_enable"][y] == 415
        if mode in ("low", "high"):
            assert r["status"] == "clock stop" and r["last_enable"][y] == 128
            assert min(r["idle_tail_reads"].values()) >= 14000
        if mode == "starve":
            assert r["last_enable"][y] == 512 + 87 and r["local_absent"] == 296
        if mode in d.GAPS:
            assert not r["local_absent"] and len(r["edges"]) == 23
        if r["id"].startswith("interrupt-"):
            fault = r["interrupt"]
            action = fault["kind"] if fault else "rejoin"
            if action == "reset":
                assert fault["board"] == y
            if action == "rejoin":
                assert mode == "aligned"
            cases[r["pair"], action, mode] += 1
    for pair in pairs:
        assert cases[pair, "rejoin", "aligned"] == 1
        assert cases[pair, "halt", "aligned"] == cases[pair, "halt", "missing"] == 1
        assert cases[pair, "reset", "high"] + cases[pair, "reset", "low"] == 1
    for mode in d.GAPS:
        cells = data["directions"][mode]
        assert set(cells) == pairs
        for direction, item in cells.items():
            assert item["events"] == 46 and item["wrap"] == 22
            if item["unresolved"]:
                assert item["minimum_ns"] is None and item["bounds_ns"] is None
            elif mode == "g0":
                assert item["bounds_ns"][1] < 0
            elif mode != "g8":
                assert item["bounds_ns"][0] > 0
        print(mode, sum(i["unresolved"] for i in cells.values()), "ambiguous / 276")
    print(
        len(final),
        "revised captures, all six directions at two loads, CPU halt / reset / rejoin OK",
    )


if __name__ == "__main__":
    data = json.loads((OUT / "measurements.json").read_text())
    rows = data["shots"]
    regression(data, rows)
    reject_damage()
    traces = json.loads((OUT / "traces.json").read_text())
    keys = {r["id"] for r in rows if "reason" not in r}
    assert keys == set(traces)
    for series, meta, raw in captures():
        key = series + "/" + meta["command"]
        if key in keys:
            assert gzip.decompress(base64.b64decode(traces[key])) == d.unpack(
                raw[meta["command"][2]]
            )
    print(len(keys), "viewer traces match packed observer samples")
