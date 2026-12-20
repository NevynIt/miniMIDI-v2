"""Reconcile C's packet measurements against the independent Studio counters."""

import csv
import json
from pathlib import Path
from statistics import median
import argparse

NONE = (1 << 32) - 1
COLUMNS = "index mode cin status key value rx submit ack onset packet frame gaps flags quiet mate".split()
COUNTS = "mode sofs missed duplicates shorts adjusted packets frames active nonzero led_tx led_messages longest_interval_us".split()
END = "reason clean us events pairs held orphans duplicates hardware_keys ignored excluded rx_errors queued".split()


def require(value, explanation):
    if not value:
        raise ValueError(explanation)


def load(path):
    return json.loads(path.read_text())


def fields(columns, values):
    return dict(zip(columns, map(int, values), strict=True))


def parse(d):
    kind = d["kind"]
    end = fields(END, d["end"][2:])
    require(
        d["end"][:2] == ["END", kind] and not end["reason"] and end["clean"] == 1,
        "Take aborted",
    )
    events = []
    phases = []
    for row in d["rows"]:
        tag, *values = row.split()
        if tag == "M":
            phases.append(fields(COUNTS, values))
        else:
            require(tag == "E", "Unknown row")
            events.append(fields(COLUMNS, values))
    require(
        [p["mode"] for p in phases] == [0, 1] and len(events) == end["events"],
        "Partial report",
    )
    require(
        end["hardware_keys"] == (len(events) if kind == "L" else end["excluded"]),
        "Replay/live crossover",
    )
    return phases, events, end


def studio(d, phases, end):
    a, b = d["before"], d["after"]
    require(
        a["streams"] == b["streams"] == 0
        and a["audio"] == b["audio"]
        and b["audio"][2] == 7,
        "Restoration",
    )
    delta = {
        k: (b[k] - a[k]) & NONE
        for k in ("under", "over", "bad", "late", "drops", "miss", "rx", "disk")
    }
    delta["faults"] = b["engine"][3] - a["engine"][3]
    counts = [
        b[k][idx] - a[k][idx] for k, idx in [("midi", 0), ("engine", 2), ("packets", 1)]
    ]
    require(counts[:2] == [end["events"]] * 2, "Studio MIDI or engine count")
    load_percent = []
    for core in ("core0", "core1"):
        busy, total = [(x - y) & NONE for x, y in zip(b[core][:2], a[core][:2])]
        load_percent.append(round(100 * busy / total, 2))
    return dict(
        midi=counts[0],
        engine=counts[1],
        packets=counts[2],
        packet_difference=counts[2] - sum(p["packets"] for p in phases),
        errors=delta,
        core_busy_percent=load_percent,
    )


def analyze(path):
    d = load(path)
    phases, events, end = parse(d)
    source = "live" if d["kind"] == "L" else "replay"
    report = {
        "source": source,
        "utc": d["utc"],
        "end": end,
        "studio": studio(d, phases, end),
        "trials": [],
    }
    for p in phases:
        if not p["sofs"]:
            continue
        require(
            p["packets"] + p["shorts"] == p["sofs"]
            and p["led_messages"] == 4 * p["led_tx"],
            "Inconsistent frame counts",
        )
        require(
            p["led_tx"] == ((p["sofs"] + 1) // 2 if p["mode"] else 0), "Feedback count"
        )
        p["gaps"] = p["missed"] + p["shorts"]
        p["attacks"] = p["pairs"] = 0
        p["latency_us"] = []
        p["forward_us"] = []
        p["ack_us"] = []
        p["frame_in_packet"] = []
        p["excluded_flags"] = []
        for i, e in enumerate(events):
            if e["mode"] != p["mode"]:
                continue
            require(
                e["index"] == i
                and 0 <= e["rx"] <= e["submit"] <= e["ack"] <= end["us"] + 1000,
                "Invalid clock",
            )
            if e["cin"] != 9 or not e["value"]:
                continue
            p["attacks"] += 1
            j = e["mate"]
            if j == NONE:
                p["excluded_flags"].append(e["flags"] | 128)
                continue
            require(
                i < j < len(events)
                and events[j]["mate"] == i
                and e["key"] == events[j]["key"]
                and (events[j]["cin"] == 8 or not events[j]["value"])
                and e["status"] % 16 == events[j]["status"] % 16,
                "Invalid release",
            )
            p["pairs"] += 1
            if e["flags"] or events[j]["flags"]:
                p["excluded_flags"].append(e["flags"] | events[j]["flags"])
                continue
            require(
                e["quiet"] >= 8
                and e["ack"] <= e["onset"] <= e["rx"] + 40000
                and e["frame"] < 49
                and e["packet"] < p["sofs"],
                "Ambiguous onset",
            )
            p["latency_us"].append(e["onset"] - e["rx"])
            p["forward_us"].append(e["submit"] - e["rx"])
            p["ack_us"].append(e["ack"] - e["rx"])
            p["frame_in_packet"].append(e["frame"])
        p["excluded"] = p["attacks"] - len(p["latency_us"])
        p["median_us"] = median(p["latency_us"]) if p["latency_us"] else None
        report["trials"].append(p)
    require(sum(p["pairs"] for p in report["trials"]) == end["pairs"], "Paired count")
    if source == "replay":
        require(
            len(events) == 16
            and len(report["trials"]) == 1
            and report["trials"][0]["mode"] == int(d["kind"] == "B"),
            "Replay size",
        )
        for i, e in enumerate(events):
            j = i // 2 % 4
            require(
                e["key"] == [62, 69, 72, 74][j]
                and e["value"] == (0 if i % 2 else [107, 85, 93, 113][j])
                and e["mate"] == (i ^ 1)
                and 0 <= e["rx"] - (250000 + i // 2 * 1000000 + i % 2 * 120000) <= 1000,
                "Replay score drift",
            )
    return report, events


def save_phrase(file, events):
    # A relative MIDI timeline. Preserve velocity, note-off form and both phases.
    with file.open("x") as f:
        out = csv.writer(f, lineterminator="\n")
        out.writerow(["time_us", "busy", "cin", "status", "key", "value"])
        for e in events:
            out.writerow(
                [
                    e["rx"] - events[0]["rx"],
                    e["mode"],
                    e["cin"],
                    e["status"],
                    e["key"],
                    e["value"],
                ]
            )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("recordings", nargs="+", type=Path)
    parser.add_argument(
        "--keep",
        type=Path,
        help="Private directory for relative key traces. Refuses overwrite.",
    )
    args = parser.parse_args()
    output = []
    if args.keep:
        args.keep.mkdir(mode=0o700, parents=True, exist_ok=True)
        require(not (args.keep.stat().st_mode & 0o077), "Private directory required")
    for f in args.recordings:
        report, events = analyze(f)
        if events and args.keep:
            save_phrase(args.keep / (f.parent.name + "-" + f.stem + ".csv"), events)
        output.append(report)
    print(json.dumps(output, indent=2))


if __name__ == "__main__":
    main()
