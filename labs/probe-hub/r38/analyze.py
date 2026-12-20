"""Decode the retained R38 data. All reads are files. No USB imports."""

import collections
import csv
import hashlib
import io
import json
from pathlib import Path
import struct
import tarfile
import inputs
from pack import RESULTS, MODES

ABC = "ABC"
NS = 1e9 / 12_288_000
N = list(inputs.frames())
M = len(N) * 256
FULL = "base pulse guard starve late lockout missed halt".split()
DIGEST = "31632b09e1a25bbfcc1e50bc2138b38be26ed751da84146273a32e99ef17ef06"


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def decode(raw, index):
    # Both markers are captured alongside that sender's actual direction.
    # FS has started before DMA sees the first byte. Bit 0 is not scored.
    fall = [j for j in range(1, len(raw)) if raw[j - 1] & 4 and not raw[j] & 4]
    fs = [j for j in range(1, len(raw)) if not raw[j - 1] & 8 and raw[j] & 8]
    require(
        len(fall) == M
        and len(fs) == len(N)
        and all(abs(x - y) <= 1 for x, y in zip(fs, fall[255::256])),
        "bad FS or bit count",
    )
    require(all(2 <= j - i <= 7 for i, j in zip(fall, fall[1:])), "unresolved clock")
    require(not any(v & ~((16 << index) | 12) for v in raw), "unexpected direction")
    lut = bytes(int(bool(v & (16 << index))) + 48 for v in range(256))
    oe = raw.translate(lut).decode()
    return [""] + [oe[i:j] for i, j in zip(fall, fall[1:])]


def masks():
    slots = list(inputs.r.trace())
    plan = "".join("".join(owner * 16 for owner in slots[n // 32]["present"]) for n in N)
    words = inputs.r.reference()
    expected = "".join(f"{v:016b}" for n in N for v in struct.unpack_from("<16H", words, n * 32))
    return plan, expected


def receive(captures, mode, owner, expected):
    channels = {}
    for rx in ABC:
        raw = captures[f"{mode}/{rx}.rx"]
        require(len(raw) == 4224, "receiver size")
        bits = "".join(f"{v:032b}" for v, in struct.iter_unpack("<I", raw))
        channels[rx] = [bits[j * M : (j + 1) * M] for j in range(3)]
    # Only compare the intended sender's assigned bits. Free wires can
    # retain charge. Never infer output enable from a received one or zero.
    errors = [
        [
            sum(data[j] != expected[j] for j, b in enumerate(owner) if b == tx)
            for tx, data in zip(ABC, channels[rx])
        ]
        for rx in ABC
    ]
    return channels, errors


def size(x):
    return round(x, 3)


def transition(samples, plan, q):
    a, b = plan[q - 1 : q + 1]
    u, v = samples[a][q - 1], samples[b][q]
    require("1" in u and "1" in v, "missing edge")
    # Use each measured local bit as its own horizontal scale.
    # This is a bin estimate, never a calibrated analog delay.
    gap = 1 - (u.rindex("1") + 1) / len(u) + v.index("1") / len(v)
    return dict(old=u, new=v, gap_ns=size(NS * gap), bin_ns=size(NS * (1 / len(u) + 1 / len(v))))


def all_switches(samples, plan):
    # Also check every repeated edge and the extra joins introduced by
    # shortening the payload. Keep them distinct from the 203 R37 records.
    for q in range(257, M):
        a, b = plan[q - 1 : q + 1]
        if a == b or "-" in (a, b):
            continue
        n = N[q // 256]
        join = q % 256 == 0 and N[q // 256 - 1] != n - 1
        yield dict(
            index=q,
            frame=n,
            bit=q % 256,
            previous=a,
            next=b,
            window_join=join,
            **transition(samples, plan, q),
        )


def boundaries(samples, plan):
    rows = []
    with (inputs.r.DATA / "edges.csv").open() as edgefile:
        for edge in csv.DictReader(edgefile):
            n = int(edge["frame"])
            slot = N.index(n, 1)
            q = slot * 256 + int(edge["bit_in_frame"])
            a, b = edge["previous"], edge["next"]
            require(not (q % 256 == 0 and n and N[slot - 1] != n - 1), "broken wrap")
            row = dict(edge, index=q, status="switch", old="", new="", gap_ns="", bin_ns="")
            if a == "-":
                row["status"] = "start"
            elif plan[q - 1] == "-":
                row["status"] = "absent"
            else:
                require(plan[q - 1 : q + 1] == a + b, "owner mismatch")
                row.update(transition(samples, plan, q))
            rows.append(row)
    require(
        len(rows) == 203 and sum(x["status"] == "switch" for x in rows) == 201, "edge inventory"
    )
    return rows


def collisions(samples, rx, plan):
    counts = collections.Counter()
    first = worst = worst_opposed = None
    # Exclude duplicate primer frame zero and the clock's terminal stall.
    for j in range(256, M):
        driven = "".join(b for b in ABC if "1" in samples[b][j])
        counts["missing"] += plan[j] != "-" and plan[j] not in driven
        counts["wrong"] += any(b != plan[j] for b in driven)
        if len(driven) < 2:
            continue
        counts["multiple"] += 1
        a, b = driven[:2]
        u, v = samples[a][j], samples[b][j]
        lo = max(x.index("1") / len(x) for x in (u, v))
        hi = min((x.rindex("1") + 1) / len(x) for x in (u, v))
        counts["intersect"] += hi > lo
        # Both separate wires are also sampled by each of three receivers.
        readings = ["".join(rx[c][ABC.index(k)][j] for k in driven) for c in ABC]
        opposite = len(set(readings)) == 1 and len(set(readings[0])) > 1
        counts["opposed"] += opposite
        point = dict(
            index=j,
            frame=N[j // 256],
            bit=j % 256,
            owners=driven,
            readings=readings,
            estimate_ns=size((lo - hi) * NS),
            bin_ns=size(NS * (1 / len(u) + 1 / len(v))),
        )
        if opposite and first is None:
            first = point
        if worst is None or point["estimate_ns"] < worst["estimate_ns"]:
            worst = point
        if opposite and (
            worst_opposed is None or point["estimate_ns"] < worst_opposed["estimate_ns"]
        ):
            worst_opposed = point
    return dict(counts, first=first, worst=worst, worst_opposed=worst_opposed)


def verify():
    file = RESULTS / "captures.tar.xz"
    require(hashlib.sha256(file.read_bytes()).hexdigest() == DIGEST, "changed archive")
    with tarfile.open(file, "r:xz") as ar:
        raw = {n: ar.extractfile(n).read() for n in ar.getnames()}
    stats = json.loads((RESULTS / "stats.json").read_text())
    plan, expected = masks()
    measurements = {}
    signals = {}
    received = {}
    for mode in MODES:
        s = stats[mode]
        report = measurements[mode] = {}
        for b in ABC:
            v = s[b]
            require(v["accepted"] == 7 and v["stale"] == 1 and v["audio"] == 0, "guard")
            require(
                v["ctrl"] == 7 and v["pad"] & 128 == 0 and v["oe"] == (v["status"] >> 13 & 1),
                "IO mux",
            )
            require(v["oe"] == int(mode in ("base", "reset")), "stopped state")
            require(v["size"] == len(raw[f"{mode}/{b}"]), "missing samples")
        if mode in FULL or mode == "pad":
            require(all(s[b][f"rx{i}"] == 8 * len(N) for i in range(3) for b in ABC), "partial RX")
            rx, errors = receive(raw, mode, plan, expected)
            received[mode] = rx
            report["rxErrors"] = errors
            if mode in ("base", "pulse", "guard", "halt"):
                require(not any(map(any, errors)), f"{mode} payload mismatch")
        if mode in FULL:
            signals[mode] = sm = {b: decode(raw[f"{mode}/{b}"], i) for i, b in enumerate(ABC)}
            c = collisions(sm, rx, plan)
            report.update(c)
            if mode == "base":
                require(
                    all(all(x & (16 << i) for x in raw["base/" + b]) for i, b in enumerate(ABC)),
                    "baseline release",
                )
            elif mode in ("guard", "pulse", "halt"):
                require(c["missing"] == c["wrong"] == 0, "phase")
                edges = boundaries(sm, plan)
                scored = [e for e in edges if e["status"] == "switch"]
                all_edges = list(all_switches(sm, plan))
                tightest = min(all_edges, key=lambda x: x["gap_ns"])
                require(
                    tightest["gap_ns"] == min(e["gap_ns"] for e in scored), "unreported minimum"
                )
                require(
                    len(all_edges) == 450 and sum(e["window_join"] for e in all_edges) == 4,
                    "all switches",
                )
                report.update(
                    all_switches=len(all_edges),
                    window_joins=sum(e["window_join"] for e in all_edges),
                    unresolved=sum(e["gap_ns"] <= e["bin_ns"] for e in all_edges),
                    unresolved_templates=sum(e["gap_ns"] <= e["bin_ns"] for e in scored),
                )
                report.update(
                    minimum=min(scored, key=lambda x: x["gap_ns"]),
                    wraps=min(
                        (e for e in scored if e["bit_in_frame"] == "0"), key=lambda x: x["gap_ns"]
                    ),
                )
            elif mode in ("lockout", "starve"):
                require(
                    not c["wrong"]
                    and c["missing"] == plan[800:].count("B")
                    and all("1" not in x for x in sm["B"][800:])
                    and s["B"]["parked"],
                    "underrun",
                )
                if mode == "lockout":
                    require(0 < s["B"]["refill"] < 654, "refill not attempted")
            elif mode == "missed":
                require(
                    all(("1" in sm["B"][j]) == (plan[j - 256] == "B") for j in range(256, M)),
                    "late join does not match one lost frame",
                )
                require(c["opposed"] > 0 and s["B"]["tx"] > 0, "missed sync")
            elif mode == "late":
                require(c["opposed"] > 0 and s["B"]["refill"] == 0, "delayed refill")
            if mode == "halt":
                item = s["B"]
                require(
                    item["before"] & item["after"] & 0x20000
                    and item["beforetrigger"] == 1
                    and item["aftertrigger"] == 0
                    and item["aftercapture"] == 0
                    and item["parked"],
                    "halt",
                )
        if mode == "pad":
            report["padCounts"] = []
            for b in ABC:
                buf = raw["pad/" + b]
                require(all((v & 0x30) in (0, 0x30) for v in buf), "override")
                report["padCounts"].append(sum(bool(v & 32) for v in buf))
        if mode in ("high", "low", "reset"):
            for b in ABC:
                buf = raw[mode + "/" + b]
                falls = sum(bool(v & 4) and not u & 4 for v, u in zip(buf, buf[1:]))
                require(
                    falls == 32 and all(bool(v & 4) == (mode == "high") for v in buf[-14000:]),
                    "clock stop",
                )
            buf = raw[mode + "/B"]
            report.update(
                falls=falls,
                final_clock=int(mode == "high"),
                final_B_enabled=sum(bool(v & 32) for v in buf[-14000:]),
            )
            if mode != "reset":
                require(
                    any(v & 32 for v in buf) and not any(v & 32 for v in buf[-14000:]),
                    "failed release",
                )
            else:
                require(
                    s["B"]["pre"] & s["B"]["held"] & 0x2000 and not s["B"]["post"] & 0x2000,
                    "watchdog",
                )
                require(all(i & 32 for i in buf), "reset reference")
                report.update(post_reset_B_enabled=(s["B"]["post"] >> 13) & 1)
    return measurements, signals, received, plan


def render(update=False):
    results, signals, _, plan = verify()
    rows = boundaries(signals["guard"], plan)
    buf = io.StringIO()
    writer = csv.DictWriter(buf, fieldnames=rows[0].keys(), lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
    for name, value in [
        ("edges.csv", buf.getvalue()),
        ("summary.json", json.dumps(results, indent=2) + "\n"),
    ]:
        path = RESULTS / name
        if update:
            path.write_text(value)
        else:
            require(path.read_text() == value, name + " changed")
    print("All 203 templates checked. 201 switches, startup and C absent.")
    print("Guard minimum", results["guard"]["minimum"])
    print("Wrap minimum", results["guard"]["wraps"])
    for k in FULL:
        r = results[k]
        print(
            k,
            "multi",
            r.get("multiple", 0),
            "opposite",
            r.get("opposed", 0),
            "wrong",
            r["wrong"],
            "missing",
            r["missing"],
        )
    for mode in ("late", "missed"):
        print(mode, results[mode]["worst"], results[mode]["first"])


if __name__ == "__main__":
    import sys

    render(sys.argv[1:] == ["--save"])
