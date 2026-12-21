"""Portable R37 replay for R38 and R48. Python 3 standard library only."""

import argparse
import csv
import gzip
import hashlib
import io
import json
import lzma
from pathlib import Path
import struct
import statistics

HERE = Path(__file__).resolve().parent
DATA = HERE / "results"
COUNT = 7500
WITNESS = (1399, 1400, 1610, 1620, 1632, 5554, 5555, 5777)
ROW = struct.Struct("<IIIHHHH")
FIELDS = "lane audio us flags work queued skew".split()
ROLES = "ABC"
EXPECTED = "60a70c5c31b27ffa152ead7eb6a2720242077e88deb628c569d20bcebd1ebe9a"


def require(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def swap(data):
    # PIO transfers two channels per LE uint32, even channel in bits 31..16.
    buf = bytearray(data)
    for i in (0, 1):
        buf[i::4], buf[i + 2 :: 4] = data[i + 2 :: 4], data[i::4]
    return bytes(buf)


def reference():
    raw = lzma.decompress((DATA / "reference.planes.xz").read_bytes())
    require(len(raw) == COUNT * 1024, "reference length")
    data = bytearray(len(raw))
    size = COUNT * 32
    for i in range(32):
        data[i::32] = raw[i * size : (i + 1) * size]
    require(sha(data) == EXPECTED, "reference changed")
    return bytes(data)


def table(header, rows):
    s = io.StringIO()
    w = csv.writer(s, lineterminator="\n")
    w.writerow(header)
    w.writerows(rows)
    return s.getvalue().encode()


def trace():
    with gzip.open(DATA / "trace.csv.gz", "rt") as f:
        yield from csv.DictReader(f)


def grant(w):
    return w[6], w[7], w[8], (w[9] << 16) | w[10]


def digest(words):
    h = a = 2166136261
    for i in range(0, 512, 16):
        for j in range(i, i + 16, 2):
            h = ((h ^ ((words[j] << 16) | words[j + 1])) * 16777619) & 0xFFFFFFFF
        for word in ((words[i + 2] << 16) | words[i + 3], words[i + 5]):
            a = ((a ^ word) * 16777619) & 0xFFFFFFFF
    return h, a


def check(data, logs):
    # Determine the active mapping from the previous on-wire grant. Only
    # the bootstrap table needs an out-of-band assignment.
    active = (
        1,
        0,
        1024,
        sum(ROLES.index(c) << (2 * i) for i, c in enumerate("AABCABAABCABCABC")),
    )
    pending = None
    records = []
    epochs = []
    events = []
    states = {}
    transitions = []
    last = None
    for k in range(COUNT):
        f0 = k * 32
        w = struct.unpack_from("<512H", data, k * 1024)
        control = w[::16]
        if pending and k == pending[1]:
            active, pending = pending, None
        version, start, end, mask = active
        owners = "".join(ROLES[(mask >> (2 * c)) & 3] for c in range(16))
        require(
            start <= k < end
            and control[:6] == (0x3701, k, version, end, mask >> 16, mask & 65535),
            f"map at {k}",
        )
        cs = 0x3701
        for part in control[:31]:
            cs = ((cs * 33) ^ part) & 0xFFFFFFFF
        require(control[31] == (cs ^ (cs >> 16)) & 65535, f"management check at {k}")
        offer = grant(control)
        decision = "-"
        if offer[0]:
            if offer[0] == version + 1 and offer[1] == end and k + 12 == end:
                require(
                    pending is None and offer[1] < offer[2] <= COUNT,
                    "overlapping lease",
                )
                pending = offer
                decision = "accept"
            else:
                require(k == 1610 and offer[0] == 1, "unexpected rejection")
                decision = "stale"
        if k == start:
            epochs.append(
                [
                    version,
                    start,
                    end,
                    f0,
                    32 * end,
                    k - 12 if k else -1,
                    owners[0],
                    owners,
                ]
            )
            # 15->0 can change on an epoch boundary. Record both entry and
            # steady-state transitions. Times are nominal BCLK bit indices.
            for kind, frame, prev in [
                ("entry", f0, last),
                ("repeat", f0 + 1, owners[-1]),
            ]:
                for ch, current in enumerate(owners):
                    if prev != current:
                        transitions.append(
                            [version, kind, frame, 16 * ch, prev or "-", current]
                        )
                    prev = current
            last = owners[-1]
        cut = 1400 <= k < 1632
        for ch in range(7, 16):
            who = ROLES.index(owners[ch])
            salt = ch * 0x129B ^ who * 0x531D ^ version * 0x3F1
            for n, value in enumerate(w[ch::16], f0):
                expected = (
                    0 if cut and who == 2 else (n * 40503 ^ (n >> 16) ^ salt) & 65535
                )
                require(value == expected, f"number at {n}/{ch}")
        if cut:
            require(not any(w[3::16]), "old C audio escaped")
        for ch in (1, 4):
            midi = w[ch::16]
            require(
                midi[0] >> 8 == 65
                and midi[1] == 0
                and midi[2] == k
                and (midi[0] & 255) <= 32
                and midi[0] % 4 == 0,
                "MIDI stamp",
            )
            for j in range((midi[0] & 255) // 4):
                op = midi[3 + 2 * j] & 255
                key, vel = divmod(midi[4 + 2 * j], 256)
                events.append([k, f0, ch, j, op, key, vel])
                if ch == 1:
                    if op == 144 and vel:
                        states[key] = vel
                    else:
                        states.pop(key, None)
        lh, ah = digest(w)
        flags = (
            version
            | (0x30 if cut else 0x70)
            | {"accept": 128, "stale": 256, "-": 0}[decision]
        )
        row = [
            k,
            f0,
            version,
            owners,
            owners.replace("C", "-") if cut else owners,
            decision,
            offer[0],
            offer[1],
            " ".join(map(str, sorted(states))) or "-",
        ]
        for board in ROLES:
            obs = ROW.unpack_from(logs[board], k * ROW.size)
            require(
                (lh, ah, flags) == (obs[0], obs[1], obs[3]),
                f"capture mismatch {board} slot {k}",
            )
            row.extend(obs)
        records.append(row)
    require(
        not states and len(events) == 223 and len(epochs) == 8 and end == COUNT,
        "score or grants",
    )
    return {
        "maps.csv": table(
            "epoch start_slot end_slot start_frame end_frame announced_slot manager owners".split(),
            epochs,
        ),
        "edges.csv": table(
            "epoch kind frame bit_in_frame previous next".split(), transitions
        ),
        "midi.csv": table(
            "slot frame channel order status key velocity".split(), events
        ),
        "trace.csv": table(
            "slot frame epoch owners present decision offered_epoch effective_slot down_switchback".split()
            + [s + "_" + f for s in ROLES for f in FIELDS],
            records,
        ),
    }


def verify():
    data = reference()
    raw = swap(data)
    report = json.loads((DATA / "stats.json").read_text())
    captures = {s: bytearray() for s in ROLES}
    for row in trace():
        for s in ROLES:
            captures[s].extend(ROW.pack(*(int(row[s + "_" + f]) for f in FIELDS)))
    witnesses = gzip.decompress((DATA / "witness.bin.gz").read_bytes())
    expected = b"".join(raw[k * 1024 : (k + 1) * 1024] for k in WITNESS)
    receipt = (DATA / "handback.txt").read_text()
    require(witnesses == expected * 3, "raw window mismatch")
    for s, cap in captures.items():
        require(
            len(cap) == COUNT * 20 and f"{s}.bin {sha(cap)}" in receipt,
            "physical log integrity",
        )
        require(f"{s}.frames {sha(expected)}" in receipt, "witness integrity")
        r = report[s]
        require(
            all(
                r[f] == 0
                for f in (
                    "late",
                    "pio",
                    "slow",
                    "localOE",
                    "invalid",
                    "skew",
                    "backlog",
                )
            ),
            "hardware faults",
        )
        require(
            (r["end"], r["slots"], r["grants"], r["stale"], r["missing"])
            == (1, 7500, 7, 1, 232),
            "take",
        )
        work = [a[4] for a in ROW.iter_unpack(cap)]
        phase = [a[2] - k * 2000 / 3 for k, a in enumerate(ROW.iter_unpack(cap))]
        require(
            (sum(work), max(work)) == (r["sum"], r["work"])
            and ROW.unpack_from(cap, (COUNT - 1) * 20)[2] == r["duration"],
            "load",
        )
        print(
            f"{s} mean {statistics.mean(work):.2f} us, peak {max(work)} us at {work.index(max(work))}, "
            f"local time residual {min(phase):.2f} to {max(phase):.2f} us, last {phase[-1]:.2f} us"
        )
    require(
        report["B"]["played"] == 48 and report["B"]["concert"] == 175, "MIDI counts"
    )
    require(
        [report["C"][i] for i in ("before", "disabled", "quiet", "after")]
        == [1, 1, 230, 1],
        "OE observations",
    )
    for name, value in check(data, captures).items():
        stored = (
            gzip.decompress((DATA / (name + ".gz")).read_bytes())
            if name == "trace.csv"
            else (DATA / name).read_bytes()
        )
        require(stored == value, name + " differs")
    print("Verified 22500 slot records and 24 complete 16-channel blocks.")
    return data


def export(data, folder):
    # Refuse to overwrite any existing folder. Separate files contain
    # projected logical contributions, with zeros in unowned positions.
    folder.mkdir()
    (folder / "lane.u16le").write_bytes(data)
    (folder / "lane.pio").write_bytes(swap(data))
    (folder / "trace.csv").write_bytes(
        gzip.decompress((DATA / "trace.csv.gz").read_bytes())
    )
    for role in ROLES:
        lane = bytearray(len(data))
        for row in trace():
            k = int(row["slot"])
            for ch, owner in enumerate(row["present"]):
                if owner == role:
                    for part in (0, 1):
                        span = slice(k * 1024 + ch * 2 + part, (k + 1) * 1024, 32)
                        lane[span] = data[span]
        (folder / (role + ".pio")).write_bytes(swap(lane))
    print("Exported logical data and per-wire projections to", folder)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--export", type=Path, help="new output directory")
    args = p.parse_args()
    data = verify()
    if args.export:
        export(data, args.export)
