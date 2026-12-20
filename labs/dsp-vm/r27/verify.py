"""Reproduce the 48 kHz performance, verify consumer taps and create the local evidence."""

import array
import csv
import hashlib
import io
import json
import math
import os
import subprocess
import sys
import wave
from pathlib import Path

here = Path(__file__).resolve().parent
b = here.parent / "build-r27"
fields = [s[6:-1] for s in (here / "trace.inc").read_text().splitlines()]
rate, end, size = 48000, 576000, 2 * len(fields)
assert sys.byteorder == "little" and size == 58 and __debug__
stop = Path("/tmp/minimidi-watch-20261219/STOP")
dst = b / "results"
dst.mkdir(exist_ok=True)
default = [1, 120, 1, 2, 117, 1, 3, 52, 1, 60, 1]
swap = [2, 120, 1, 1, 117, 1, 3, 52, 1, 60, 1]
room_off = [2, 120, 1, 0, 117, 1, 3, 52, 48, 60, 1]
edits = [
    [0, *default],
    [151451, *swap],
    [288124, *swap[:8], 48, 60, 1],
    [290317, *room_off],
    [332811, *default[:9], 65, 2],
    [403320, *default[:9], 0, 2],
]
cases = {
    "live": [[0, *default]],
    "envelopes48": [[0, 1, 120, 48, 2, 117, 48, 3, 52, 1, 60, 1]],
    **{f"bell{w}": [[0, *default[:8], w, 60, 1]] for w in [32, 48, 64]},
    "all48": [[0, 1, 120, 48, 2, 117, 48, 3, 52, 48, 60, 1]],
    "repatch": edits,
    "bassKeys": [[0, *default[:10], 2]],
    "released": [[0, *default[:9], 0, 1]],
    "silentClock": [[0, *default[:10], 0]],
    "step": [[0, *default]],
    "jump": [[0, *default]],
    "straight": [[0, *default]],
}


def sha(data):
    return hashlib.sha256(data).hexdigest()


def perform(name, width, exe="perform"):
    if stop.exists():
        raise SystemExit("STOP")
    score, glide = {"jump": 2, "straight": 1}.get(name, 0), int(name != "step")
    text = f"{score} {glide} {width}\n" + "".join(
        " ".join(map(str, row)) + "\n" for row in cases[name]
    )
    data = subprocess.check_output([b / exe], input=text.encode())
    assert len(data) == end * size
    return data


def channel(raw, field):
    return array.array(
        "h", memoryview(raw).cast("h")[fields.index(field) :: len(fields)]
    )


def write_csv(name, columns, rows):
    with (dst / (name + ".csv")).open("w") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(columns.split())
        writer.writerows(rows)


def stereo(raw):
    out = array.array("h", [0]) * (end * 2)
    out[0::2] = channel(raw, "left")
    out[1::2] = channel(raw, "right")
    return out


def save(name, pcm):
    stream = io.BytesIO()
    with wave.open(stream, "wb") as w:
        w.setparams((2, 2, rate, end, "NONE", ""))
        w.writeframes(pcm.tobytes())
    (b / (name + ".wav")).write_bytes(stream.getvalue())


def check_score(name, raw):
    run = name if name in ("jump", "straight") else "takeover"

    def read(file):
        with (here.parent / "r05/results" / file).open() as f:
            return [
                r
                for r in csv.DictReader(f)
                if r["run"] == run and r.get("board", "A") == "A"
            ]

    writes = read("trace.csv")
    where = channel(raw, "writes")
    last = channel(raw, "lastOrder")
    actual = [channel(raw, k) for k in ("colour", "feedback", "pan")]
    assert sum(where) == len(writes)
    for row in writes:
        n = int(row["frame"])
        if last[n] == int(row["order"]) and name == "step":
            assert [v[n] for v in actual] == [
                int(row[k]) for k in ("colour", "feedback", "pan")
            ]
    assert where[0] == 2 and last[0] == 6
    if run == "takeover":
        assert where[288000] == 2 and last[288000] == 23 and last[308417] == 28
    if run == "jump":
        assert not any(where[1:]) and [v[-1] for v in actual] == [1058, 4200, 0]
    for row in read("probe.csv"):
        n = int(row["frame"])
        cols = "step" if name == "step" else "linear"
        if n < end:
            assert [v[n] for v in actual] == [int(row[cols + k]) for k in "CFP"]


def metric(x, ref):
    return math.sqrt(sum((a - b) ** 2 for a, b in zip(x, ref)) / len(x))


def level(samples, hz):
    # Project the first second of the actual consumer read onto integer-Hz tones.
    t = 2 * math.pi * hz / rate
    sine = sum(x * math.sin(t * i) for i, x in enumerate(samples[:rate]))
    cosine = sum(x * math.cos(t * i) for i, x in enumerate(samples[:rate]))
    return round(2 * math.hypot(sine, cosine) / rate, 1)


def verify_reads(name, raw):
    get = lambda field, raw=raw: channel(raw, field)
    source = [array.array("h", [0]) * end, get("drumEnv"), get("bassEnv"), get("bell")]
    for j, key in enumerate(["filterIn", "sendIn", "tremoloIn", "triggerIn"]):
        seen = get(key)
        for i, change in enumerate(cases[name]):
            start = change[0]
            finish = cases[name][i + 1][0] if i + 1 < len(cases[name]) else end
            src, width = (
                (change[-1], 1) if j == 3 else (change[j * 3 + 1], change[j * 3 + 3])
            )
            values = source[src]
            if width == 1:
                assert seen[start:finish] == values[start:finish]
            else:
                assert all(
                    seen[n] == values[n - n % width] for n in range(start, finish)
                )
    # Verify both VM taps and the room multiplication at representative payloads.
    for n in [
        0,
        22,
        47,
        48,
        64,
        127,
        899,
        10000,
        151450,
        151451,
        288124,
        308417,
        332811,
        403320,
        end - 1,
    ]:
        change = next(e for e in reversed(cases[name]) if e[0] <= n)
        row = dict(
            zip(
                fields,
                memoryview(raw).cast("h")[n * len(fields) : (n + 1) * len(fields)],
            )
        )

        def unit(i, key, row=row, change=change):
            value = row[key]
            return (value + 32768) // 2 if change[i] == 3 else value

        assert row["cutoff"] == 1320 + (unit(1, "filterIn") * change[2] // 127) * 3 // 4
        assert row["send"] == unit(4, "sendIn") * change[5] // 127
        assert row["gain"] == 32767 - (32767 - unit(7, "tremoloIn")) * change[8] // 127
        assert row["roomIn"] == (row["filtered"] * row["send"] + 16384) // 32768


def main():
    summary = []
    events = []
    trace = []
    runs = []
    watched = {
        0,
        17,
        21,
        22,
        23,
        31,
        32,
        47,
        48,
        63,
        64,
        1021,
        1493,
        151450,
        151451,
        288000,
        288123,
        288124,
        288125,
        288363,
        290316,
        290317,
        308416,
        308417,
        308656,
        316800,
        332811,
        403320,
        460800,
        470400,
        504299,
        504300,
        575999,
    }
    ref = perform("live", 48)
    original = stereo(ref)
    for name, plan in cases.items():
        raw = ref if name == "live" else perform(name, 48)
        digest = sha(raw)
        widths = (
            [1, 24, 32, 47, 49, 64, 0] if name in ("live", "all48", "repatch") else [0]
        )
        for width in widths:
            assert sha(perform(name, width)) == digest, (name, width)
        pcm = stereo(raw)
        # Catch a DC residue in either channel without fading or trimming the output.
        last = end - 1 - next(i for i, v in enumerate(reversed(pcm)) if v) // 2
        assert last < end - rate // 2, (name, last)
        if name == "live":
            assert last > 4 * 115200 and any(channel(raw, "echo")[460800:])
        runs.append(
            {
                "name": name,
                "edits": plan,
                "score": {"jump": 2, "straight": 1}.get(name, 0),
                "glide": int(name != "step"),
                "sha256": digest,
                "pcm": sha(pcm),
            }
        )
        if name in ("live", "all48", "repatch", "envelopes48"):
            save(name, pcm)
        get = lambda field, raw=raw: channel(raw, field)
        verify_reads(name, raw)
        check_score(name, raw)
        ons, offs, edges = get("on"), get("off"), get("edge")
        attacks = [(i, n) for i, n in enumerate(ons) if n]
        assert [x for i, x in attacks] == [x for x in offs if x]
        assert all(edges[i] for i, n in attacks)
        if name in ("silentClock", "released"):
            assert not attacks and not any(get("glass"))
        elif name == "bassKeys":
            assert len(attacks) == 16
        elif name == "repatch":
            assert raw[: 151451 * size] == ref[: 151451 * size]
            assert (
                raw[151451 * size : 151452 * size] != ref[151451 * size : 151452 * size]
            )
            assert not any(get("roomIn")[290317:332811])
            assert get("send")[290316] > 0 and get("send")[290317] == 0
            assert get("tremoloIn")[288124] == 100 and get("lastOrder")[288124] == 25
            assert get("note")[151450] == get("note")[151451] == 67
            assert get("filterIn")[151451] == 2791 and get("sendIn")[151451] == 18891
            assert any(get("wetL")[290317:332811]) and not any(ons[403320:])
            assert [n for n in ons[332811:403320] if n] == [77, 72, 68]
        else:
            assert len(attacks) == 28 and attacks[0] == (22, 60)
            assert all(
                get(k) == channel(ref, k) for k in ["drum", "bass", "edge", "on", "off"]
            )
        if name in ("live", "bassKeys", "repatch"):
            trigger = get("triggerIn")
            for n, key in attacks:
                events.append([name, n, n // 48, n % 48, trigger[n], key])
        if name in ("live", "all48", "repatch"):
            for n in sorted(watched):
                trace.append(
                    [
                        name,
                        n,
                        n // 48,
                        n % 48,
                        *memoryview(raw).cast("h")[29 * n : 29 * (n + 1)],
                    ]
                )
        bell = get("tremoloIn")
        rms = metric(pcm, original)
        if name in ("live", "bell32", "bell48", "bell64"):
            freq = {"live": 1000, "bell32": 500, "bell48": 0, "bell64": 250}[name]
            if freq:
                assert level(bell, freq) > 22000
            else:
                assert min(bell) == max(bell)
        if name == "all48":
            assert get("filterIn")[22] == 0 and get("filterIn")[48] > 0
        if name == "live":
            assert get("filterIn")[22] > 7500
            beats = [
                bar * 115200 + i
                for bar in range(4)
                for i in [17, 21619, 36011, 57631, 72029, 93623, 108007]
            ]
            delays = [hit[0] - beat for hit, beat in zip(attacks, beats, strict=True)]
            assert 0 <= min(delays) <= max(delays) < 48
            print(f"Drum onset lag {min(delays)} to {max(delays)} frames")
        if name == "envelopes48":
            assert all(get(k) == channel(ref, k) for k in ["tremoloIn", "gain"])
        if name.startswith("bell"):
            assert all(get(k) == channel(ref, k) for k in ["send", "cutoff", "glass"])
        summary.append(
            [
                name,
                len(attacks),
                sum(edges),
                max(abs(v) for v in pcm),
                f"{rms:.2f}",
                *(level(bell, hz) for hz in [250, 500, 1000]),
                last,
                sha(pcm),
                digest,
            ]
        )
        print(*summary[-1][:8], flush=True)
    write_csv(
        "comparison",
        "case attacks edges peak stereoResidualRms bell250Hz bell500Hz bell1000Hz lastOutputFrame pcmSHA256 traceSHA256",
        summary,
    )
    write_csv("events", "case frame window48 offset48 detector note", events)
    write_csv("trace", "case frame window48 offset48 " + " ".join(fields), trace)
    write_csv(
        "patches",
        "case frame filterSource filterCC filterWidth sendSource sendCC sendWidth tremoloSource tremoloCC tremoloWidth heldRoot trigger",
        [[name, *edit] for name, plan in cases.items() for edit in plan],
    )
    (b / "runs.json").write_text(json.dumps(runs))
    if os.getenv("SANITIZE") == "1":
        assert (
            sha(perform("repatch", 0, "sanitized"))
            == runs[list(cases).index("repatch")]["sha256"]
        )
        print("Sanitized repatch matched all frames.")


if __name__ == "__main__":
    main()
