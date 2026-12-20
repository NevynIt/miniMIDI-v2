"""One reproducible offline check. Compare direction records, never fuse their time axes."""

import copy
import hashlib
import json
import sys
import tarfile
import synthetic as synth
from decode import ABC, BadCapture, FIRST, inspect, local, presence, unpack
from synthetic import HERE, OUT, EDGES

sys.path.insert(0, str(HERE.parent / "r67"))
import analyze as prev


def independent(files, mode, n):
    stop = mode in ("high", "low", "reset")
    signals = {b: local(files[b], b, n, stop, 32 if n == 44 else 128) for b in ABC}
    active, multi = presence(signals, 256 if n == 44 else 1)
    result = {"source": "separate clocks", "multi": multi}
    if stop:
        result["tail"] = [
            sum(bool(t & (16 << i)) for t in files[b][-14000:])
            for i, b in enumerate(ABC)
        ]
        return result
    bits = {b: prev.wire_bits(files[b + ".rx"]) for b in ABC}
    j = 256 * (prev.R38.index(32768) if n == 44 else 2) + 133
    result.update(
        at133=active[j],
        values={
            b: "".join(bits[r][ABC.index(b) * 11264 + j] for r in ABC)
            for b in active[j]
        },
    )
    start = 256 if n == 44 else 1
    opposed = 0
    for i, owners in enumerate(active[start:], start):
        if len(owners) < 2:
            continue
        samples = {
            "".join(bits[r][ABC.index(b) * 11264 + i] for b in owners) for r in ABC
        }
        if len(samples) == 1 and len(set(samples.pop())) > 1:
            opposed += 1
    result["opposed"] = opposed
    if mode in ("missed", "periodic", "interval"):
        assert result["at133"] == "AB" and result["values"] == {"A": "000", "B": "111"}
    return result


def archive():
    folder = HERE.parent / "build/r67/up/results"
    blob = folder / "captures.tar.xz"
    assert (
        hashlib.sha256(blob.read_bytes()).hexdigest()
        == "31632b09e1a25bbfcc1e50bc2138b38be26ed751da84146273a32e99ef17ef06"
    )
    target = json.loads((folder / "summary.json").read_text())
    rows = {}
    with tarfile.open(blob) as ar:
        for mode in (
            "missed",
            "guard",
            "starve",
            "late",
            "lockout",
            "halt",
            "high",
            "low",
            "reset",
        ):
            d = {
                p.split("/")[1]: ar.extractfile(p).read()
                for p in ar.getnames()
                if p.startswith(mode + "/")
            }
            out = independent(d, mode, 44)
            rows["R38 " + mode] = out
            if "tail" in out:
                assert bool(out["tail"][1]) == (mode == "reset")
            else:
                assert (out["multi"], out["opposed"]) == (
                    target[mode].get("multiple", 0),
                    target[mode].get("opposed", 0),
                )
    target = json.loads((prev.OUT / "summary.json").read_text())
    for run, cases in prev.unpack(prev.OUT / "captures.tar.xz").items():
        for mode, raw in cases.items():
            if mode in ("pad", "resume"):
                continue  # no local FS in pad, intentional long BCLK in resume
            out = independent(raw, mode, 44 if mode in ("base", "missed") else 12)
            ref = target[run][mode]
            assert out["multi"] == ref["multiple"]
            if "tail" in out:
                assert not any(out["tail"])
            else:
                assert out["opposed"] == ref["opposed"]
            rows["R67 " + run + " " + mode] = out
    old = prev.unpack(prev.OUT / "first/captures.tar.xz")
    rejected = 0
    for run, cases in old.items():
        for mode, d in cases.items():
            if mode in ("base", "missed", "pad", "resume", "high", "low", "reset"):
                continue
            for b in ABC:
                try:
                    local(d[b], b)
                except BadCapture as err:
                    assert str(err) == b + " local marker count"
                    rejected += 1
    assert rejected == 7
    return rows


def damaged():
    m, d = synth.generate("71CA09g32")
    tests = {}

    def bad(name, meta, raw):
        q = inspect(meta, raw)
        assert q["status"] == "inconclusive" and "reason" in q, (name, q)
        tests[name] = q["reason"]

    for name, b, key, v in [
        ("stall", "C", "stall", 1),
        ("DMA fault", "C", "dma", 1),
        ("short DMA", "C", "left", 5),
        ("extra clock owner", "B", "clock", 3),
        ("data enabled", "C", "oe", 4),
        ("local not parked", "B", "parked", 0),
        ("stop chain", "C", "finish", 0),
        ("write pointer", "C", "pos", 24),
    ]:
        meta = copy.deepcopy(m)
        meta["boards"][b][key] = v
        bad(name, meta, d)
    bad("missing word", m, dict(d, C=d["C"][:-4]))
    bad("bit rot", m, dict(d, C=bytes([d["C"][0] ^ 1]) + d["C"][1:]))
    bad("missing sender", m, {"C": d["C"], "B": d["B"]})

    def drop(s):
        del s[5033:5043]
        s.extend([32] * 10)

    bad("dropped cycle", *synth.adjusted(m, d, drop))

    def lose_fs(s):
        for i in range(5000, 5020):
            s[i] &= 31

    bad("missing FS", *synth.adjusted(m, d, lose_fs))

    def one(s):
        # Remove a single clock sample from a nine-tick bit and repack.
        i = next(i for i in range(32, 400) if EDGES[i + 1] - EDGES[i] == 9)
        del s[EDGES[i] + 3]
        s.append(32)

    bad("one sample", *synth.adjusted(m, d, one))

    def extra(s):
        s[4000] ^= 16

    bad("extra edge", *synth.adjusted(m, d, extra))
    return tests


def vectors():
    samples = {}
    for observer, first in [("C", "A"), ("B", "A"), ("A", "B")]:
        m, d = synth.generate("71" + observer + first + "01g0")
        pair = {}
        samples[observer] = pair
        assert (
            inspect(*synth.force(m, d, 12))["edges"][0]["reason"] == "sentinel absent"
        )
        for t in (4, -6, 1, 0):
            meta, raw = synth.force(m, d, t)
            output = inspect(meta, raw)
            row = output["edges"][0]
            assert row["ticks"] == t and row["kind"] == (
                "gap" if t > 2 else "overlap" if t < -2 else "unresolved"
            )
            assert output["local_multi"] == 0 and output["release"] == "unproven"
            # Show only the first mid-frame edge in the educational viewer.
            z = EDGES[128] - 22
            pair[str(t)] = dict(
                row=row, origin=z, samples=list(unpack(raw[observer])[z : z + 50])
            )

        def held(s):
            for i in range(EDGES[128], EDGES[128] + 120):
                s[i] |= 1 << ABC.index(first)

        q = inspect(*synth.adjusted(m, d, held))
        assert q["status"] == "inconclusive" and q["edges"][0]["kind"] == "unresolved"
        for mode in ("missed", "exact", "g32"):
            cmd = "71" + observer + first + "02" + mode
            synth.save(OUT / "examples" / cmd, *synth.generate(cmd))
    return samples


def main():
    if not __debug__:
        raise SystemExit("Run tests with assertions enabled")
    rows = archive()
    print(len(rows), "separate-clock trials, 7 damaged sender traces rejected")
    print("R38 missed", rows["R38 missed"], "late", rows["R38 late"]["multi"])
    print("R67 exact", rows["R67 faults3 perframe"])
    samples = vectors()
    faults = damaged()
    print("Injected", len(faults), "invalid captures, all rejected")
    matrix = synth.check()
    print(
        len(matrix), "native queue simulations, three observers and both writer orders"
    )
    bundle = {
        "source": "synthetic",
        "vectors": samples,
        "replays": rows,
        "faults": faults,
        "matrix": matrix,
    }
    path = HERE / "results" / "offline.json"
    if sys.argv[1:] == ["--update"]:
        path.write_text(
            json.dumps(bundle, separators=(",", ":"), sort_keys=True) + "\n"
        )
    assert json.loads(path.read_text()) == bundle
    print("PASS. No device input.")


if __name__ == "__main__":
    main()
