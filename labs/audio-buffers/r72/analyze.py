"""Recompute the page and the measurements from the digital archive and native queues."""

from collections import Counter, defaultdict
from functools import lru_cache
import base64
import gzip
import json
from pathlib import Path
import sys
import tarfile

from pack import OUT, LAB

sys.path.insert(0, str(LAB / "r71"))
import decode as d
import synthetic
import run

PILOT = "5078072b6f9c1ebe6a47095c60e7b243a8a1845e3bcf8bdca42df54f7992c514"
BASE = "748d7f4f95cec8f270f25e30f7e2a542ead3ffdc1d72394e7c8a843e25ce079e"
SHIFT = "c44a7a419d160fdfe5e9b6f207b232fb9750664413853f0013aaea23bb8f7048"
IMAGES = {PILOT: "pilot", BASE: "initial", SHIFT: "later", run.IMAGE: "revised"}
queues = lru_cache(maxsize=256)(synthetic.queues)


def captures():
    with tarfile.open(OUT / "rotations.tar.xz", "r|xz") as archive:
        raw = {}
        for file in archive:
            series, shot, leaf = file.name.split("/")
            assert file.isfile() and file.size <= d.SIZE
            data = archive.extractfile(file).read()
            if leaf == "manifest.json":
                assert not raw
                meta = json.loads(data)
                assert meta["source"] == "R72 pins"
                key = series, shot
            else:
                assert key == (series, shot) and leaf in d.ABC and leaf not in raw
                raw[leaf] = data
                if len(raw) == 3:
                    assert shot == meta["command"]
                    yield series, meta, raw
                    raw = {}
        assert not raw


def verify_interruption(info, pair):
    if not info:
        return
    assert info["board"] in pair
    if info["kind"] == "halt":
        assert info["board"] != "A"
        for tag in ("pre", "post"):
            assert info[tag + "core"] & 0x20000
            assert not info[tag + "pad"] & 0x2000
        assert (
            info["pretrigger"] == 1 and not info["posttrigger"] and not info["postleft"]
        )
    else:
        assert info["kind"] == "reset"
        assert not any(info[k] & 0x2000 for k in ("before", "held", "after"))


def audit(series, meta, raw):
    cmd = meta["command"]
    w, x, y, mode = d.assignment(cmd)
    pins = d.unpack(raw[w])
    group = IMAGES[meta["image"]]
    load = meta.get("loaded", False)
    interrupt = meta.get("interruption")
    verify_interruption(interrupt, x + y)
    stats = meta["boards"]
    for k in d.ABC:
        assert stats[k]["audio"] == stats[k]["oe"] == 0
        assert stats[k]["copies"] >= 1800 if load else not stats[k].get("copies")
    result = d.inspect(meta, raw)
    result.update(
        id=series + "/" + cmd,
        build=group,
        loaded=load,
        interrupt=interrupt,
        mode=mode,
        pair=x + y,
        observer=w,
    )
    if "reason" in result:
        return result, None
    low, rate = d.clock(pins, mode, True)
    result["first_high"] = d.edges(pins, 16, True)[0]
    highs = d.edges(pins, 16, True)
    if rate:
        # Replay possible WAIT phases against the *observer's* BCLK.
        # This is a timing sensitivity test. Sender clocks are independent.
        result["turnaround"] = {}
        for delay in (2, 3):
            starts = [
                max(low[j], highs[j - 1] + delay + 2) + 8
                for j in range(32, d.FRAMES * 256, 256)
            ]
            result["turnaround"][str(delay)] = dict(
                old_misses=sum(
                    start >= low[33 + 256 * i] for i, start in enumerate(starts)
                ),
                new_misses=sum(
                    not low[33 + 256 * i] <= start + 5 < low[34 + 256 * i]
                    for i, start in enumerate(starts)
                ),
            )
    result["period_ticks"] = dict(
        sorted(Counter(b - a for a, b in zip(low[1:], low[2:])).items())
    )
    if rate:
        result["max_residual_ticks"] = round(
            max(
                abs((a - low[256]) - (i - 256) * rate / 12288000)
                for i, a in enumerate(low)
                if i
            ),
            4,
        )
    want = queues(cmd)
    stopped = mode in ("high", "low")
    oe = {b: d.local(raw[b], b, stop=stopped) for b in (x, y)}
    active, _ = d.presence(oe)
    result["opposing"] = sum(
        len(enabled) > 1
        and (
            (pins[low[j] + 9] >> d.ABC.index(x)) ^ (pins[low[j] + 9] >> d.ABC.index(y))
        )
        & 1
        for j, enabled in enumerate(active)
    )
    result["scored"] = len(active) - 1
    result["anomalies"] = {}
    result["compared_pins"] = 0
    result["last_enable"] = {}
    result["idle_tail_reads"] = {}
    for b in (x, y):
        mask = 1 << d.ABC.index(b)
        v = oe[b]
        errors = [j for j in range(1, len(v)) if v[j] != bool(want[b][j] & 1)]
        scored = [j for j in range(1, len(v)) if v[j] and want[b][j] & 1]
        bad = [
            j for j in scored if bool(pins[low[j] + 9] & mask) != bool(want[b][j] & 2)
        ]
        result["compared_pins"] += len(scored)
        if errors or bad:
            result["anomalies"][b] = dict(
                oe=len(errors), bits=errors[:12], level=len(bad), positions=bad[:12]
            )
        result["last_enable"][b] = max(
            (j for j in range(1, len(v)) if v[j]), default=None
        )
        result["idle_tail_reads"][b] = next(
            (i for i, byte in enumerate(reversed(raw[b])) if byte & (mask << 4)), d.SIZE
        )
    # Keep every crossing, including ambiguous levels. A second threshold
    # crossing in the sentinel window defeats a unique signed gap.
    for row in result["edges"]:
        j = (row["frame"] - d.FIRST) * 256 + row["bit"]
        row["sample"] = low[j]
        if "reason" in row:
            a = row["direction"][0]
            mask = 1 << d.ABC.index(a)
            lo = low[j - d.GAPS[mode] - 1] + 6
            hi = low[j] + 9
            row["changes"] = [
                i for i in range(lo + 1, hi + 96) if (pins[i] ^ pins[i - 1]) & mask
            ]
    # The viewer can pan through the entire single-observer record.
    event = 128 if stopped else 512 + (88 if mode == "starve" else 133)
    if result["anomalies"] or series == "repair":
        # Replay the first divergence from the transmitter's queue. In
        # the matched retest use the same word, even if it is now correct.
        bad = sorted(
            j
            for issue in result["anomalies"].values()
            for j in issue["bits"] + issue["positions"]
        )
        if bad or mode == "aligned":
            event = bad[0] if bad else 128
            result["compare"] = dict(
                frame=d.FIRST + event // 256,
                bit=event % 256,
                expected="".join(b for b in (x, y) if want[b][event] & 1),
                actual=active[event],
                next=active[event + 1],
            )
    result["focus"] = low[event] + 9
    return result, pins


def summary(rows):
    out = {}
    for key in IMAGES.values():
        sub = [r for r in rows if r["build"] == key]
        rates = [r["relative_hz"] for r in sub if r.get("relative_hz")]
        out[key] = dict(
            shots=len(sub),
            rejected=[r["id"] for r in sub if "reason" in r],
            exceptions=[r["id"] for r in sub if r.get("anomalies")],
            samples=sum(r.get("samples", 0) for r in sub),
            scored=sum(r.get("scored", 0) for r in sub),
            level_checks=sum(r.get("compared_pins", 0) for r in sub),
            rates=[min(rates), max(rates)] if rates else [],
        )
    return out


def boundaries(rows):
    groups = defaultdict(list)
    for r in rows:
        if r["build"] != "revised":
            continue
        for edge in r.get("edges", []):
            groups[r["mode"], edge["direction"]].append((r["id"], edge))
    out = defaultdict(dict)
    for (mode, pair), items in sorted(groups.items()):
        valid = [(name, e) for name, e in items if e["kind"] != "unresolved"]
        worst = (
            min(valid, key=lambda item: item[1]["ticks"])
            if len(valid) == len(items)
            else None
        )
        example = worst or next(
            item for item in items if item[1]["kind"] == "unresolved"
        )
        out[mode][pair] = dict(
            events=len(items),
            wrap=sum(e["bit"] == 0 for _, e in items),
            unresolved=len(items) - len(valid),
            minimum_ns=worst[1]["ns"] if worst else None,
            bounds_ns=worst[1]["bounds_ns"] if worst else None,
            record=example[0],
            frame=example[1]["frame"],
            bit=example[1]["bit"],
        )
    return out


def main():
    rows = []
    traces = {}
    for series, m, raw in captures():
        r, pins = audit(series, m, raw)
        rows.append(r)
        if pins is not None:
            traces[r["id"]] = base64.b64encode(gzip.compress(pins, mtime=0)).decode()
    data = dict(summary=summary(rows), directions=boundaries(rows), shots=rows)
    print(json.dumps(data["summary"], indent=1))
    file = OUT / "measurements.json"
    payload = OUT / "traces.json"
    if sys.argv[1:] == ["--update"]:
        for name, value in ((file, data), (payload, traces)):
            name.write_text(json.dumps(value, separators=(",", ":")) + "\n")
    else:
        assert json.loads(file.read_text()) == json.loads(json.dumps(data))
        saved = json.loads(payload.read_text())
        assert set(saved) == set(traces)
        for k, v in traces.items():
            assert gzip.decompress(base64.b64decode(saved[k])) == gzip.decompress(
                base64.b64decode(v)
            )


if __name__ == "__main__":
    main()
