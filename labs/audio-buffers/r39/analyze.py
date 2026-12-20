"""Recheck the raw R39 SRAM and register records. No driver imported."""

from pathlib import Path
import json, sys, io, tarfile, hashlib
from bench import IMAGE, QUALIFY, SPLIT, SHARED, check_stats, command
from judge import ABC, REC, need, phase_result, read, edges

results = Path(__file__).resolve().parent / "results"


def pads(record, peer=None, level=None, ctrl=7):
    need(sorted(record) == list(ABC), "incomplete pads")
    for b, x in record.items():
        need(
            x["ctrl"] == ctrl
            and x["pad"] == 66 + (4 * (1 + level) if b == peer else 0),
            "pad setting",
        )
        need(
            not (x["oe"] or x["dir"] & 112 or x["status"] & 0x3000),
            "driver still active",
        )
        if level is not None:
            need(
                x["changed"] == 0 and x["level"] == level == (x["status"] >> 17 & 1),
                "input failed",
            )


def one(case, files, spec=sys.modules[__name__]):
    get = lambda name: files[case + "/" + name]
    m = json.loads(get("manifest.json"))
    need(m["case"] == case and m["image"] == spec.IMAGE, "wrong fixture")
    iso = case.startswith("I")
    count = 1 if iso else 4
    need(len(m["phases"]) == count, "incomplete")
    need(all(len(get(b)) == count * REC for b in ABC), "record length")
    pads(m["start"], ctrl=5)
    if iso:
        p = m["bias"]
        peer = ABC[(ABC.index(case[1]) + 1) % 3]
        need(p["peer"] == peer, "pull provider")
        pads(p["before"])
        for i in [0, 1]:
            pads(p[str(i)], peer, i)
            pads(p["clear" + str(i)])
    else:
        need(m["replaysRejected"], "replay")
    reports = []
    for i, phase in enumerate(m["phases"]):
        need(sorted(phase["stats"]) == list(ABC), "missing board")
        need(
            phase["commands"] == {b: command(case, i, b) for b in ABC},
            "command mismatch",
        )
        spec.check_stats(case, i, phase["stats"])
        pads(phase["idle"], ctrl=5)
        if case[0] == "G":
            pads(phase["parked"])
        blobs = {b: get(b)[i * REC : (i + 1) * REC] for b in ABC}
        reports.append(spec.phase_result(case, i, phase["stats"], blobs))
    return reports


def load(folder, cases):
    return {
        f"{c}/{name}": (folder / c / name).read_bytes()
        for c in cases
        for name in ["manifest.json", *ABC]
    }


def pack(files, path):
    with tarfile.open(path, "w:xz") as tar:
        for name, data in sorted(files.items()):
            item = tarfile.TarInfo(name)
            item.size = len(data)
            tar.addfile(item, io.BytesIO(data))


def unpack(path):
    with tarfile.open(path, "r:xz") as tar:
        return {x.name: tar.extractfile(x).read() for x in tar}


def compute(files, cases):
    allcases = {}
    for c in cases:
        phases = one(c, files)
        m = json.loads(files[c + "/manifest.json"])
        last = phases[-1]
        entry = dict(
            bits=sum(p["bits"] for p in phases),
            words=last["words"],
            boards=last["boards"],
        )
        if c[0] == "I":
            p = m["bias"]
            value = files[c + "/" + c[1]][: m["phases"][0]["stats"][c[1]]["size"]]
            local = last["boards"][c[1]]
            if c[2] == "D":
                mask = 16
                first, span = local["first"], local["last"] - local["first"]
            else:
                mask = 32
                seq = local["groups"]
                interval = (sum(seq[-1][:2]) - sum(seq[0][:2])) / 1280
                first, span = 8 * interval, 768 * interval
            entry["trace"] = [
                [round(768 * (a - first) / span, 2), round(768 * (b - first) / span, 2)]
                for a, b in zip(edges(value, mask, True), edges(value, mask, False))
            ]
            entry.update(
                peer=p["peer"],
                levels=[
                    "".join(str(p[str(v)][b]["level"]) for b in ABC) for v in [0, 1]
                ],
            )
        else:
            rx = {}
            for b in ABC:
                data = files[c + "/" + b][3 * REC + 32000 :][: last["bits"] // 2]
                if c[0] == "G":
                    rx[b] = [f"{x:08x}" for x in read(data, 0)]
            entry.update(
                votes=[m["phases"][1]["stats"][b]["yes"] for b in ABC],
                commit=[m["phases"][2]["stats"][b]["ok"] for b in ABC],
                rx=rx,
                expected=[w for p in phases[:3] for w in p["words"]],
                n=sum(1 for j, w in enumerate(last["words"]) if w and j % 8),
            )
        allcases[c] = entry
        print(
            c,
            entry["bits"],
            entry.get("n"),
            [x.get("enabled", x.get("pulses")) for x in last["boards"].values()],
        )
    return allcases


if __name__ == "__main__":
    cases = SPLIT + QUALIFY + SHARED
    archive = results / "samples.tar.xz"
    replay = results / "replay.json"
    if len(sys.argv) == 3 and sys.argv[1] == "--pack":
        data = load(Path(sys.argv[2]), cases)
        compute(data, cases)
        pack(data, archive)
    after = unpack(archive)
    final = compute(after, cases)
    text = json.dumps(final, indent=2) + "\n"
    if len(sys.argv) == 3 and sys.argv[1] == "--pack":
        replay.write_text(text)
    need(replay.read_text() == text, "stale replay")
    print(
        "raw bytes",
        sum(map(len, after.values())),
        hashlib.sha256(archive.read_bytes()).hexdigest(),
    )
