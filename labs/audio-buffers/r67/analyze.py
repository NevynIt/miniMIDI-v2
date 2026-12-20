"""Offline R67 replay. Decode measured directions separately from RX levels."""

import argparse
import gzip
import hashlib
import json
import struct
import sys
import tarfile
from pack import OUT, MODES

sys.path.insert(0, str(OUT.parents[1] / "r37"))
import replay as r37

ABC = "ABC"
NS = 1e9 / 12_288_000
FIRST = 32766
SWITCH = 32768
STOP = ("high", "low", "reset")
BAD = ("missing", "repeat", "invalid", "haltbad")
MASK = dict(noA=6, noB=5, noC=3, delay=5, old=5, wrong=5)
OLD = ("base", "missed")
R38 = [0] + [
    v
    for k in (
        0,
        32768,
        44800,
        51520,
        51840,
        52224,
        70304,
        131200,
        177760,
        184864,
        195200,
    )
    for v in range(max(k - 1, 0), k + 3)
]
DATA = r37.reference()
TRACE = list(r37.trace())
OWNERS = sum(ABC.index(x) << (2 * i) for i, x in enumerate(TRACE[1024]["owners"]))


def check(cond, *msg):
    if not cond:
        raise ValueError(msg)


def packet(session, n, kind, who, epoch=2, start=SWITCH):
    values = [
        0x67000000 + (session << 16) + n,
        0x6700 + kind,
        who,
        epoch,
        start,
        32778,
        OWNERS,
    ]
    h = 0x6710
    for v in values:
        h = ((h ^ v) * 16777619) & 0xFFFFFFFF
    return tuple(values + [h])


def verify_acks(raw, m):
    proof = json.loads(raw["proof.json"])
    session = proof["A"]["session"]
    mask = MASK.get(m, 7)
    final = mask == 7 and m != "lost"
    for b in ABC:
        p = proof[b]
        records = list(struct.iter_unpack("<8I", raw[b + ".ack"]))
        first = 32654 + int(b == "B" and m == "join")
        lost = b == "B" and m == "post"
        sent = 0 if m == "no" + b else 56 if b == "B" and m == "delay" else 32
        check(
            p
            == dict(
                ready=1,
                session=session,
                first=first,
                second=first + 1,
                mask=mask,
                sent=sent,
                commit=int(final and not lost and m != "lose" + b),
                lost=int(lost),
                last=32765,
                count=32766 - first,
                oe=0,
            ),
            m,
            b,
            "vote report",
            p,
        )
        expect = [packet(session, first, 1, 0), packet(session, first + 1, 1, 0)]
        for i, k in enumerate(ABC):
            a = packet(
                session,
                32686,
                2,
                i,
                epoch=1 if i == 1 and m == "old" else 2,
                start=32768 + int(i == 1 and m == "wrong"),
            )
            if m == "no" + k or (k == "B" and m == "delay"):
                a = (0,) * 8 if i else packet(session, 32686, 1, 0)
            expect.append(a)
        expect.extend(
            [
                packet(session, 32710, 2, 1) if m == "delay" else (0,) * 8,
                packet(session, 32734, 3 if final else 1, 0),
            ]
        )
        check(
            records == expect,
            m,
            b,
            "physical packets",
            [(k, v, w) for k, (v, w) in enumerate(zip(records, expect)) if v != w],
        )
    return dict(
        session=session,
        mask=mask,
        final=final,
        first=proof["B"]["first"],
        granted="".join(b for b in ABC if proof[b]["commit"]),
    )


def decode(buf, b, m, n):
    bit = 16 << ABC.index(b)
    check(not any(x & ~(bit | 12) for x in buf), m, b, "other pin")
    fall = [j for j in range(1, len(buf)) if buf[j - 1] & 4 and not buf[j] & 4]
    fs = [j for j in range(1, len(buf)) if not buf[j - 1] & 8 and buf[j] & 8]
    stop = m in STOP
    check(
        len(fall) == (128 if stop else n * 256)
        and len(fs) == (0 if stop else n)
        and all(abs(x - y) <= 1 for x, y in zip(fs, fall[255::256])),
        m,
        b,
        "clock",
        len(fall),
        len(fs),
    )
    gap = 0
    for k, (x, y) in enumerate(zip(fall, fall[1:]), 1):
        if m == "resume" and k == 128:
            gap = y - x
        else:
            check(2 <= y - x <= 7, m, b, "bit bins", k, y - x)
    if m == "resume":
        check(gap > 500, "missing pause")
    lut = bytes(48 + int(bool(v & bit)) for v in range(256))
    oe = buf.translate(lut).decode()
    seq = [""] + [oe[x:y] for x, y in zip(fall, fall[1:])]
    stop_run = 0
    if stop or m == "resume":
        # The falling edge issuing bit 128 also starts the forced pause.
        x = fall[127]
        u = oe[x : fall[128] if gap else len(buf)]
        stop_run = u.rfind("1") + 1
        check(
            (1 <= stop_run <= 5) if b == "B" else stop_run == 0, m, b, "stop", stop_run
        )
        check("1" not in oe[x + 5 :], m, b, "output restarted")
        if stop:
            check(
                all(bool(z & 4) == (m == "high") for z in buf[-14000:]),
                "wrong stop level",
            )
            seq.append(u[:6])
    if m != "base":
        check("1" not in oe[fall[-1] + 6 :], m, b, "tail")
    return seq, stop_run, gap


def word(n, w):
    v = struct.unpack_from("<16H", DATA, n * 32)
    a = n >= SWITCH
    return {
        2: (v[2 if a else 1] << 16) | v[10],
        4: (v[8] << 16) | v[1 if a else 2],
        6: (v[3] << 16) | v[13 if a else 9],
    }[w]


def wanted(n, w):
    return TRACE[n // 32]["owners"][{2: 10, 4: 8, 6: 3}[w]]


def wire_bits(data):
    return "".join(f"{v:032b}" for v, in struct.iter_unpack("<I", data))


def legacy(m, seq, rx):
    plan = "".join("".join(k * 16 for k in TRACE[n // 32]["present"]) for n in R38)
    bits = "".join(
        f"{x:016b}" for n in R38 for x in struct.unpack_from("<16H", DATA, n * 32)
    )
    active = []
    for j, k in enumerate(plan):
        on = ""
        for b in ABC:
            ix = j - (256 if b == "B" and m == "missed" else 0)
            assigned = ix >= 0 and plan[ix] == b
            if j:
                check(
                    ("1" in seq[b][j]) == (m == "base" or assigned),
                    m,
                    b,
                    "legacy OE",
                    j,
                )
            if assigned:
                on += b
                check(
                    all(rx[r][b][j] == bits[ix] for r in ABC), m, b, "legacy payload", j
                )
        active.append(on)
    return plan, active


def expected(m, j, session):
    i, z = divmod(j, 256)
    n = FIRST + i
    w, off = divmod(z, 32)
    if w == 0:
        if m == "interval" and (i + 1) % 4:
            return "-", {}
        token = 0x67000000 + (session << 16) + (n - i % 4 if m == "periodic" else n)
        if i == 2 and m in BAD:
            if m == "repeat":
                token -= 1
            elif m == "invalid":
                token ^= 1 << 20
            else:
                return "-", {}
        if m == "resume" and i:
            return "-", {}
        return "A", {"A": str((token >> (31 - off)) & 1)}
    if w not in (2, 4, 6):
        return "-", {}
    target = wanted(n, w)
    levels = {}
    for b in ABC:
        actual = n
        if b == "B" and m in ("interval", "periodic"):
            if not 1 <= i <= (2 if m == "interval" else 3):
                continue
            actual -= 1
        if wanted(actual, w) != b:
            continue
        if m == "resume" and j > 128:
            continue
        if b == "B" and (
            m in ("perframe", "post") or (m in ("starve", "late") and j > 599)
        ):
            continue
        if n >= SWITCH and (m in BAD or m in MASK or m in ("lost", "lose" + b)):
            continue
        levels[b] = str((word(actual, w) >> (31 - off)) & 1)
    return target, levels


def analyze(raw, m):
    stats = json.loads(raw["stats.json"])
    report = {} if m in OLD else verify_acks(raw, m)
    n = len(R38) if m in OLD else 12
    seq = {}
    rx = {}
    pad = []
    for b in ABC:
        t = stats[b]
        check(
            t["size"] == len(raw[b])
            and t["accepted"] == 7
            and t["stale"] == 1
            and not t["audio"]
            and t["ctrl"] == 7
            and not t["pad"] & 128,
            m,
            b,
            "mux",
        )
        check(
            t["oe"] == (t["status"] >> 13 & 1) == int(m == "base"), m, b, "release", t
        )
        if m not in OLD:
            check(t["parked"] and t["timer"], m, b, "timer")
        check(
            [t[f"rx{i}"] for i in range(3)] == [4 if m in STOP else 8 * n] * 3,
            m,
            b,
            "missed RX",
        )
        rx[b] = {
            k: wire_bits(raw[b + ".rx"][i * 1408 : i * 1408 + 32 * n])
            for i, k in enumerate(ABC)
        }
        if m == "pad":
            check(all(x & 48 in (0, 48) for x in raw[b]), "pad override")
            pad.append(sum(bool(x & 32) for x in raw[b]))
            continue
        seq[b], run, pause = decode(raw[b], b, m, n)
        if b == "B" and run:
            report.update(stop_bins=run, pause_bins=pause, queued_words=t["tx"])
            check(t["tx"] > 0, m, "no backlog")
    if m in ("halt", "haltbad"):
        t = stats["B"]
        check(
            t["before"] & t["after"] & 0x20000
            and t["beforetrigger"] == 1
            and not (t["aftertrigger"] or t["aftercapture"] or t["afterstatus"] & 8192),
            "halt",
        )
    if m == "reset":
        t = stats["B"]
        check(not ((t["pre"] | t["held"] | t["post"]) & 8192), "reset")
    if m == "late":
        check(stats["B"]["at"] >= 20 and 0 < stats["B"]["refill"] < 145, "late refill")
    if m == "pad":
        for j in range(3072):
            for b, v in expected(m, j, report["session"])[1].items():
                check(all(rx[r][b][j] == v for r in ABC), m, b, j, "pad repeat payload")
        check(all(pad), m, "no pad pulses")
        report.update(pad=pad)
        return report, None
    if m in OLD:
        plan, active = legacy(m, seq, rx)
    else:
        plan = []
        active = []
        for j in range(len(seq["A"])):
            target, levels = expected(m, j, report["session"])
            plan.append(target)
            on = "".join(b for b in ABC if "1" in seq[b][j]) if j else ""
            active.append(on)
            if j:
                check(
                    on == "".join(levels),
                    m,
                    j,
                    "OE",
                    on,
                    levels,
                    [seq[b][j][:12] for b in ABC],
                )
            if j < 128 or (m not in STOP and not (m == "resume" and j == 128)):
                for k, v in levels.items():
                    check(
                        all(rx[r][k][j] == v for r in ABC),
                        m,
                        k,
                        j,
                        "payload",
                        v,
                        [rx[r][k][j] for r in ABC],
                    )
    return score(m, report, plan, active, seq, rx)


def score(m, out, plan, active, seq, rx):
    old = m in OLD
    start = 256 if old else 1
    if m == "base":
        active = [ABC] * len(plan)
    both = wrong = missing = opposed = overlap = 0
    last = None
    gaps = []
    for j in range(start, len(plan)):
        k = plan[j]
        v = active[j]
        missing += k != "-" and k not in v
        wrong += any(b != k for b in v)
        if len(v) > 1:
            both += 1
            sampled = ["".join(rx[r][b][j] for b in v) for r in ABC]
            opposed += len(set(sampled)) == 1 and len(set(sampled[0])) > 1
            u = [seq[b][j] for b in v]
            overlap += max(x.find("1") / len(x) for x in u) < min(
                (1 + x.rfind("1")) / len(x) for x in u
            )
        if len(v) == 1:
            if (
                last is not None
                and active[last] != v
                and not old
                and m not in STOP
                and m != "resume"
            ):
                l = seq[active[last]][last]
                r = seq[v][j]
                est = NS * (
                    j - last - (1 + l.rfind("1")) / len(l) + r.find("1") / len(r)
                )
                bins = NS * (1 / len(l) + 1 / len(r))
                gaps.append(
                    (
                        round(est, 3),
                        round(bins, 3),
                        round(est - bins, 3),
                        last,
                        j,
                        active[last] + v,
                    )
                )
            last = j
    if m not in ("base", "missed", "interval", "periodic"):
        check(not wrong and not both, m, "wrong owner")
        check(all(g[4] - g[3] >= 33 for g in gaps), m, "guard")
    if m in ("interval", "periodic"):
        check(both == wrong == 32 and opposed > 0, "coarse sync")
    if m == "missed":
        check(both == wrong == 304 and opposed > 0, "R38 slip")
    if m == "base":
        check(both == 11008, "dedicated")
    out.update(
        scored=len(plan) - start,
        wrong=wrong,
        multiple=both,
        overlap=overlap,
        opposed=opposed,
        missing=missing,
    )
    if gaps:
        out.update(
            changes=len(gaps), minimum=min(gaps), sensitivity=min(g[2] for g in gaps)
        )
    if m in STOP:
        return out, None
    if not old:
        # Count whole valid B dry and C return samples. A truncated
        # low message after a complete high PCM half needn't mute PCM.
        def available(i, b):
            pos = (144 if i < 2 else 64) if b == "B" else 192
            return all(active[i * 256 + j] == b for j in range(pos, pos + 16)) and not (
                b == "B" and m in ("interval", "periodic")
            )

        out["audio_gaps"] = [sum(not available(i, b) for i in range(12)) for b in "BC"]
    n = R38.index(SWITCH) if old else 2
    j = 256 * n + 133
    witness = {b: [seq[b][j], "".join(rx[r][b][j] for r in ABC)] for b in ABC}
    out["at133"] = witness
    if m in ("periodic", "interval", "missed"):
        check(
            active[j] == "AB" and witness["A"][1] == "000" and witness["B"][1] == "111",
            m,
            "counterexample",
        )
    if m == "perframe":
        check(active[j] == "A", "exact frame")
    # One row per bit, from observed directions. At entry, the first
    # marker preceded the sampler, so omit the first frame in the viewer.
    frames = []
    for i in range(1, len(plan) // 256):
        s = slice(256 * i, 256 * i + 256)
        frames.append(
            dict(
                n=R38[i] if old else FIRST + i,
                oe=["".join("1" if "1" in x else "0" for x in seq[b][s]) for b in ABC],
                target="".join(plan[s]),
                value=[rx["A"][b][s] for b in ABC],
            )
        )
    return out, frames


ARCHIVES = {
    "first": "21676880ea97cf8779636e96c88b83323f629ce01f309162c827d801d85fa406",
    "second": "b1d1be522ad0fb43bfaf1cef15b6a1f77ca0bea3e37baf8b17d8136bb7bb249d",
    "results": "65ae39d33bf07f72b8171ce5683435dfe3dae640993905d214f5a6d81242abe6",
}


def unpack(path):
    check(
        hashlib.sha256(path.read_bytes()).hexdigest() == ARCHIVES[path.parent.name],
        "archive digest",
    )
    with tarfile.open(path, "r:xz") as ar:
        groups = {}
        for name in ar.getnames():
            run, mode, file = name.split("/")
            groups.setdefault(run, {}).setdefault(mode, {})[file] = ar.extractfile(
                name
            ).read()
    return groups


def regress():
    # Keep both failed builds. A missing clock mirror edge is a rejected
    # measurement, even when it falls entirely within a guard word.
    first = unpack(OUT / "first/captures.tar.xz")
    second = unpack(OUT / "second/captures.tar.xz")
    missing = []
    for run, cases in first.items():
        for m, raw in cases.items():
            if m in OLD or m in STOP or m == "pad":
                continue
            for b in ABC:
                try:
                    decode(raw[b], b, m, 12)
                except ValueError as ex:
                    check(
                        ex.args[0] == (m, b, "clock", 3071, 12), "unexpected edge error"
                    )
                    missing.append(m + b)
    check(
        sorted(missing)
        == sorted("delayC joinB loseAC postB recoverB recoverC starveC".split()),
        "first recorder",
        missing,
    )
    for raw, m, want in [
        (
            first["control1"]["missed"],
            "missed",
            ("missed", "C", "legacy payload", 8945),
        ),
        (
            second["faults2"]["starve"],
            "starve",
            ("starve", "C", 1493, "payload", "0", ["1", "0", "0"]),
        ),
    ]:
        try:
            analyze(raw, m)
        except ValueError as ex:
            check(ex.args[0] == want, "missed regression", ex)
        else:
            raise ValueError("bad trace accepted")
    wire = wire_bits(first["control1"]["missed"]["A.rx"][2816:])
    discrepancies = []
    for i, n in enumerate(R38):
        v = struct.unpack_from("<16H", DATA, n * 32)
        for c, who in enumerate(TRACE[n // 32]["present"]):
            if who != "C":
                continue
            for b, x in enumerate(f"{v[c]:016b}"):
                j = i * 256 + c * 16 + b
                if wire[j] != x:
                    discrepancies.append(j)
    check(discrepancies == [8945, 8958, 9154, 9692], "original C to A bit errors")
    print(
        "Rejected 7 missing edges and reproduced C to A errors in both preliminary builds."
    )


def run(update):
    regress()
    summary = {}
    viewer = {}
    evidence = unpack(OUT / "captures.tar.xz")
    check(
        list(evidence)
        == [f"{group}{k}" for k in (3, 4, 5) for group in ("faults", "control")],
        "repetitions",
    )
    handback = (OUT / "handback.txt").read_text()
    for signal, count in [
        ("probe released", 6),
        ("No grant, all three arms rejected", 6),
        ("49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True", 36),
        ("MOVING True APC flagged True Counts 2 1 1 1 1", 12),
    ]:
        check(handback.count(signal) == count, "handback", signal)
    clean_bits = 0
    for run, cases in evidence.items():
        series = run.rstrip("0123456789")
        check(list(cases) == MODES[series], run, "incomplete")
        session = 0
        for m, raw in cases.items():
            out, f = analyze(raw, m)
            if "session" in out:
                session += 1
                check(out["session"] == session, run, m, "reused session")
            summary.setdefault(run, {})[m] = out
            if m not in OLD + ("periodic", "interval", "pad"):
                clean_bits += out["scored"]
            if f and m not in viewer and m != "resume":
                viewer[m] = dict(
                    result=out, frames=[u for u in f if 32767 <= u["n"] <= 32770]
                )
        print(run, len(cases), "trials verified")
    check(clean_bits == 231477, "coverage")
    print(
        clean_bits,
        "guarded positions checked, excluding both periodic controls, dedicated and legacy",
    )
    for name, value in [
        ("summary.json", json.dumps(summary, indent=2) + "\n"),
        ("replay.json.gz", json.dumps(viewer, separators=(",", ":"))),
    ]:
        path = OUT / name
        contents = value.encode()
        if update:
            path.write_bytes(
                gzip.compress(contents, mtime=0) if name.endswith(".gz") else contents
            )
        check(
            (
                gzip.decompress(path.read_bytes())
                if name.endswith(".gz")
                else path.read_bytes()
            )
            == contents,
            name + " changed",
        )
    print(
        "captures sha256",
        hashlib.sha256((OUT / "captures.tar.xz").read_bytes()).hexdigest(),
    )


if __name__ == "__main__":
    args = argparse.ArgumentParser()
    args.add_argument("--update", action="store_true")
    run(args.parse_args().update)
