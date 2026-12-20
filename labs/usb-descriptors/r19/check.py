"""Compare a private R19 take or replay its timing and PCM digest offline."""

import csv
import gzip
import itertools
import json
import struct
import subprocess
import sys
from collections import Counter, namedtuple
from hashlib import sha256
from pathlib import Path

HERE = Path(__file__).resolve().parent
SAVED = HERE / "results"
ROW = struct.Struct("<IHh6H196s")
FIELDS = [
    "sof_us",
    "sof",
    "bytes",
    "in_start_us",
    "in_done_us",
    "submit_us",
    "ack_us",
    "peer_done_us",
    "flags",
]
Timing = namedtuple("Timing", FIELDS)


def need(condition, reason):
    if not condition:
        raise ValueError(reason)


def attack(pcm):
    for i, (l, r) in enumerate(struct.iter_unpack("<hh", pcm)):
        if l or r:
            return i
    raise ValueError("Silent take")


def compare(local, actual):
    # One integer offset for the whole take, including both stereo channels.
    lag = attack(actual) - attack(local)
    need(0 <= lag < 48 * 20, "Initial timing out of range")
    expected = (bytes(4 * lag) + local)[: len(actual)]
    need(len(actual) == len(expected), "Local render too short")
    diff = sum(
        a != b
        for a, b in zip(
            struct.iter_unpack("<I", actual), struct.iter_unpack("<I", expected)
        )
    )
    return lag, diff


def report(rows, local, pcm, before, after, end):
    need(len(rows) == 896, "Incomplete take")
    need(all(r.bytes in (188, 192, 196) for r in rows), "Bad IN packet")
    expected_frames = sum(r.bytes // 4 for r in rows)
    need(len(pcm) == expected_frames * 4, "Length mismatch")
    sends = [i for i, r in enumerate(rows) if r.flags & 1]
    need(sends == list(range(64, 737, 96)), "Missing MIDI completion")
    peer = [i for i, r in enumerate(rows) if r.flags & 2]
    need(
        len(peer) == int(end[3]) and peer == list(range(0, 896, 2))[: len(peer)],
        "Unexpected APC traffic",
    )
    need(end[:3] == ["END", "896", "8"] and end[5:7] == ["1", "1"], "Incomplete close")
    need(after["streams"] == after["engine"][0] == 0, "Stream or engine still active")
    need(
        after["engine"][2] - before["engine"][2] == 8,
        "Unexpected number of engine events",
    )
    need(
        after["packets"][1] - before["packets"][1] == len(rows),
        "Studio packet count differs",
    )
    lag, diff = compare(local, pcm)
    first = attack(pcm)
    offset = first
    for i, r in enumerate(rows):
        if offset < r.bytes // 4:
            break
        offset -= r.bytes // 4
    dt = (r.sof_us + r.in_done_us - rows[64].sof_us - rows[64].submit_us) % (1 << 32)
    jumps = [(b.sof - a.sof) % 2048 for a, b in itertools.pairwise(rows)]
    errors = {
        k: after[k] - before[k]
        for k in ("under", "over", "bad", "late", "drops", "miss", "rx", "disk")
    }
    errors["engine_faults"] = after["engine"][3] - before["engine"][3]
    busy = {}
    for k in ("core0", "core1"):
        used, total = [(a - b) % (1 << 32) for a, b in zip(after[k][:2], before[k][:2])]
        busy[k] = {
            "busy_us": used,
            "window_us": total,
            "percent": round(100 * used / total, 2),
        }
    return {
        "frames": expected_frames,
        "packets": len(rows),
        "sizes_bytes": dict(Counter(str(r.bytes) for r in rows)),
        "missed_sof": sum(n - 1 for n in jumps if n),
        "duplicate_sof": jumps.count(0) + int(end[4]),
        "max_sof_interval_us": max(
            (b.sof_us - a.sof_us) % (1 << 32) for a, b in itertools.pairwise(rows)
        ),
        "midi_acks": len(sends),
        "midi_rx": after["midi"][0] - before["midi"][0],
        "max_midi_ack_us": max(rows[n].ack_us - rows[n].submit_us for n in sends),
        "apc_reads": len(peer),
        "max_peer_done_us": max(r.peer_done_us for r in rows),
        "max_in_done_us": max(r.in_done_us for r in rows),
        "first_nonzero_frame": first,
        "first_packet": i,
        "index_in_packet": offset,
        "submit_to_packet_done_us": dt,
        "lag_frames": lag,
        "unequal_frames": diff,
        "pcm_sha256": sha256(pcm).hexdigest(),
        "studio": busy,
        "studio_errors": errors,
    }


def main(folder=None):
    with (SAVED / "inventory.csv").open() as source:
        nodes = [
            d
            for d in csv.DictReader(source)
            if (d["vid"], d["pid"]) == ("cafe", "4052")
        ]
    duet = json.loads((HERE.parent / "artifacts/duet.json").read_text())
    need(
        len(nodes) == 1
        and nodes[0]["config_sha256"] == sha256(bytes(duet["config"])).hexdigest(),
        "Studio configuration mismatch",
    )
    local = subprocess.check_output([HERE.parent / "build/r19/local"])
    need(len(local) == 896 * 48 * 4 and attack(local) == 3073, "Changed local render")
    result = {"local_sha256": sha256(local).hexdigest(), "local_first": attack(local)}
    if folder is None:
        log = (SAVED / "run.log").read_text().splitlines()
        states = [json.loads(s[2:]) for s in log if s.startswith("S ")]
        stored = json.loads((SAVED / "results.json").read_text())
    trace = []
    for n, name in enumerate("AB"):
        if folder is not None:
            meta = json.loads((folder / (name + ".json")).read_text())
            before, after, end = meta["before"], meta["after"], meta["end"]
            data = list(ROW.iter_unpack((folder / name).read_bytes()))
            rows = [Timing(*r[:-1]) for r in data]
            pcm = b"".join(r[-1][: r[2]] for r in data)
            trace.extend((name, *r) for r in rows)
        else:
            before, after = states[2 * n : 2 * n + 2]
            end = next(s.split()[1:] for s in log if s.startswith(name + " END "))
            with gzip.open(SAVED / "timing.csv.gz", "rt") as fp:
                rows = [
                    Timing(*map(int, row[1:]))
                    for row in csv.reader(fp)
                    if row[0] == name
                ]
            # No saved recordings. Recreate the predicted take from the
            # measured delay and check it against the ORIGINAL capture hash.
            pcm = (bytes(4 * stored[name]["lag_frames"]) + local)[
                : 4 * stored[name]["frames"]
            ]
        info = report(rows, local, pcm, before, after, end)
        result[name] = info
        need(info["apc_reads"] == 448 * n and info["midi_rx"] == 8, "Unexpected load")
        need(
            not any(info[k] for k in ("missed_sof", "duplicate_sof", "unequal_frames"))
            and not any(info["studio_errors"].values()),
            "Detected errors",
        )
        if folder is None:
            need(info == stored[name], "Timing or captured PCM digest changed")
        print(
            name,
            info["frames"],
            "frames,",
            info["lag_frames"],
            "frames delay, exact match",
        )
    if folder is None:
        need(result == stored, "Local source changed")
    else:
        lines = [("take", *FIELDS), *trace]
        csv_bytes = "".join(",".join(map(str, row)) + "\n" for row in lines).encode()
        (folder / "timing.csv.gz").write_bytes(gzip.compress(csv_bytes, mtime=0))
        (folder / "results.json").write_text(json.dumps(result, indent=2) + "\n")
    # Negative controls for a silent packet, a one-frame slip and a bad channel.
    for bad in (
        local[:16000] + bytes(192) + local[16192:],
        local[:16000] + local[16004:] + bytes(4),
        local[:16000] + bytes(2) + local[16002:],
    ):
        need(compare(local, bad)[1] > 0, "Undetected damage")


if __name__ == "__main__":
    main(Path(sys.argv[1]) if len(sys.argv) > 1 else None)
