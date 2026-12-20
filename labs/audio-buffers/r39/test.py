"""Regression checks against real captures. No hardware."""

from analyze import ABC, QUALIFY, SPLIT, SHARED, results, one, unpack
from judge import REC, local, phase_result
import json


def corrupt(files, case, name, change):
    path = case + "/" + name
    copied = dict(files)
    copied[path] = change(copied[path])
    try:
        one(case, copied)
    except ValueError:
        return
    raise AssertionError(f"accepted damaged {case} {name}")


def metadata(files, case, update):
    def edit(raw):
        record = json.loads(raw)
        update(record)
        return json.dumps(record).encode()

    corrupt(files, case, "manifest.json", edit)


def flip(raw, offset, bit):
    buf = bytearray(raw)
    buf[offset] ^= bit
    return bytes(buf)


def primer():
    # Earlier, dedicated-lane image. FS and the first OE rise at sample 35.
    # The mirrored BCLK fall is one read later. Do not waive earlier drive.
    files = unpack(results / "primer.tar.xz")
    meta = json.loads(files["SW0011/manifest.json"])
    assert meta["image"].startswith("d3e2e15b13ad")
    for i, phase in enumerate(meta["phases"]):
        raw = {b: files["SW0011/" + b][i * REC : (i + 1) * REC] for b in ABC}
        phase_result("SW0011", i, phase["stats"], raw)
    sample = files["SW0011/A"][: meta["phases"][0]["stats"]["A"]["size"]]
    assert local(sample, 4, 256, False)[1]["first"] == 35
    for i in [34, 36]:
        try:
            local(flip(sample, i, 16), 4, 256, False)
        except ValueError:
            continue
        raise AssertionError(f"accepted invalid first pulse at sample {i}")


def shared_totals(data):
    bits = checked = 0
    payload = []
    for c in SHARED:
        phases = one(c, data)
        bits += sum(p["bits"] for p in phases)
        checked += sum(b["checked"] for p in phases for b in p["boards"].values())
        payload.extend(w[0] for i, w in enumerate(phases[-1]["words"]) if i % 8 and w)
    peers = [sum(w != b for w in payload) for b in ABC]
    assert (bits, checked, len(payload), peers) == (23808, 768, 135, [86, 98, 86])
    print(
        bits,
        "shared bit positions,",
        checked,
        "RX checks,",
        peers,
        "peer payload checks",
    )


def run():
    primer()
    data = unpack(results / "samples.tar.xz")
    shared_totals(data)
    first = unpack(results / "isolation.tar.xz")
    split = unpack(results / "rehearsal.tar.xz")
    for c in QUALIFY:
        one(c, first)
    for c in SPLIT:
        one(c, split)
    for b in ABC:
        metadata(data, "I" + b + "P0", lambda d: d["bias"]["1"][b].update(level=0))
        metadata(
            data, "I" + b + "D1", lambda d: d["bias"]["clear0"][b].update(pad=0x46)
        )
        metadata(data, "GP0102", lambda d: d["phases"][1]["stats"][b].update(yes=5))
        metadata(
            data, "GP0102", lambda d: d["phases"][3]["stats"][b].update(status=0x2000)
        )
        corrupt(data, "GP0102", b, lambda raw: flip(raw, 32000, 16))
        corrupt(data, "GP0102", b, lambda raw: raw[:-1])
    print(
        "Checks reject weak-pull failures, retained pull, missing vote, active output, changed data and truncated records"
    )


if __name__ == "__main__":
    run()
