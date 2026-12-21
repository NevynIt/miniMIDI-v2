"""Offline R84 proof. Use the complete stopped-to-stopped PCM range and board markers."""

import array
import hashlib
import json
from pathlib import Path
import sys


def need(ok, why):
    if not ok:
        raise ValueError(why)


def parse(text):
    pairs = [p.split("=") for p in text.split()]
    return {k: int(v, 16 if k == "hash" else 10) for k, v in pairs}


def inspect(p):
    rows = [json.loads(s) for s in (p / "events.jsonl").read_text().splitlines()]
    ui = [r for r in rows if r["kind"] == "ui"]
    terminal = [r for r in rows if r["kind"] == "uart"]
    for row in ui:
        if "error" in row:
            raise ValueError(row)
        if "scope" in row:
            row["metrics"] = parse(row["scope"])

    def find(action, rev, stream=True):
        return next(
            r
            for r in ui
            if r["action"] == action
            and "current" in r
            and r["current"].split()[2] == str(rev)
            and r["metrics"]["input"] == int(stream)
        )

    baseline = find("read", 3)["metrics"]
    final = find("read", 6, False)["metrics"]
    need(final["input"] == 0 and baseline["packets"] > 0, "Stream")
    frames = final["played"] - baseline["played"]
    need(frames > 48000 and frames % 48 == 0, "Insufficient audio")
    pcm = (p / "return.s16").read_bytes()
    ref = (p.parent / "glass.s16").read_bytes()
    digest = hashlib.sha256
    need(
        digest(ref).hexdigest()
        == "e1000151053691d2f1523d3ff44c76ed3649728f688d0e5777b47b825e1f25f2",
        "Score drift",
    )
    need(frames * 4 < len(ref) and len(pcm) % 4 == 0, "PCM extent")
    expected = ref[: frames * 4]
    i = pcm.find(expected[:768])
    need(i >= 0 and i % 4 == 0, "Opening not found")
    actual = pcm[i : i + len(expected)]
    need(len(actual) == len(expected), "Missing tail")
    samples = array.array("h", expected)
    if sys.byteorder != "little":
        samples.byteswap()
    fnv = 2166136261
    for s in samples:
        fnv = ((fnv ^ (s & 65535)) * 16777619) & 0xFFFFFFFF
    need(fnv == final["hash"], "Onboard checksum differs from native")
    mismatch = sum(
        actual[j : j + 4] != expected[j : j + 4] for j in range(0, len(actual), 4)
    )
    need(not mismatch, f"{mismatch} PCM frames differ")
    need(
        not any(pcm[:i]) and not any(pcm[i + len(expected) :]),
        "Unexpected audio outside playback",
    )
    need(
        final["short"] == final["drops"] == 0
        and final["transport"] - baseline["transport"] == 2,
        "Transport/stream fault",
    )
    need(
        final["closes"] - baseline["closes"] == final["opens"] - baseline["opens"] == 3,
        "DTR sequence",
    )
    windows = []
    for rev, label in [(3, "Reopen"), (4, "Lost reply"), (6, "Panel replay")]:
        event = find("link", rev)
        m = event["metrics"]
        a = m["down"] - baseline["played"]
        b = m["up"] - baseline["played"]
        need(
            0 < a < b < frames
            and a % 48 == b % 48 == 0
            and m["transport"] == baseline["transport"] + 1,
            "Bad interval",
        )
        need(event["state"].startswith("true\t-3\t-1\t"), "Not playing at reopen")
        audio = actual[a * 4 : b * 4]
        need(any(audio), "Silent interval")
        windows.append(
            dict(
                label=label,
                revision=rev,
                begin=a,
                end=b,
                frames=b - a,
                ms=(b - a) // 48,
                nonzero=sum(
                    audio[k : k + 4] != bytes(4) for k in range(0, len(audio), 4)
                ),
            )
        )
    for a, b in zip(windows, windows[1:]):
        need(a["end"] < b["begin"], "Overlapping intervals")
    need(
        not any(
            "overrun" in line.lower()
            for line in (p / "capture.log").read_text().splitlines()
        ),
        "Host overrun",
    )
    need(
        sum(1 for r in rows if r.get("text", "").startswith("local a,b,c=")) == 1,
        "Unexpected retry",
    )
    lost = next(
        i for i, r in enumerate(rows) if r.get("text", "").startswith("local a,b,c=")
    )
    wire = [
        r
        for r in rows[lost:]
        if r["kind"] in {"open", "close", "send", "reply", "uart"}
    ]
    need(
        [r["kind"] for r in wire[:6]]
        == ["send", "close", "uart", "uart", "open", "send"],
        "Lost reply sequence",
    )
    need(
        wire[2]["value"] == wire[6]["value"] == "read\tplay\t4"
        and wire[5]["text"] == "mm.seq.recordStart()\n",
        "Read before retry",
    )
    need(0 < wire[1]["us"] - wire[0]["us"] < 600000, "Late close")
    need(
        terminal[-2]["value"] == "read\tplay\t6"
        and terminal[-1]["value"] == "ramOnly\tplay\tclean\t0\tmediaClosed",
        "Final state",
    )
    timing = {}
    if "active" in final:
        n = final["active"] - baseline["active"]
        need(n == frames // 48, "UAC packet count")
        need(baseline["active"] == 0, "Earlier active stream")
        timing = dict(
            blocks=n,
            nominalUs=1000 * n,
            elapsedUs=final["elapsed"],
            errorUs=final["elapsed"] - n * 1000,
            meanRenderUs=round(final["spent"] / n, 2),
            worstRenderUs=final["worst"],
            maxIntervalUs=final["interval"],
            sofErrors=final["sofErrors"],
            late=final["late"],
        )
    return dict(
        timing=timing,
        lostReplyCloseUs=wire[1]["us"] - wire[0]["us"],
        played=frames,
        captured=len(pcm) // 4,
        leading=i // 4,
        tail=(len(pcm) - i - len(actual)) // 4,
        pcmSHA256=digest(actual).hexdigest(),
        fnv=f"{fnv:08x}",
        mismatch=mismatch,
        windows=windows,
        baseline=baseline,
        final=final,
    )


def settings(p, fixture=None):
    rows = [json.loads(s) for s in (p / "events.jsonl").read_text().splitlines()]
    fixture = fixture or p.parent / "lua/build-r69/score/r47/fixtures/settings.jsonl"
    expected = [json.loads(s) for s in fixture.read_text().splitlines()][:8]
    panel = [r["value"] for r in rows if r["kind"] == "uart"]
    ui = [r for r in rows if r["kind"] == "ui"]
    need(
        ui[1]["action"] == "partial" and panel[0] == "read\tplay\t0", "Incomplete line"
    )
    need(panel[2] == "read\tplay\t2" and panel[3] == "true", "Panel arm")
    wire = [
        ui[0]["current"],
        "incomplete" + panel[0][4:],
        panel[1],
        ui[2]["current"],
        ui[3]["answer"],
        "applied" + ui[4]["current"][4:],
        ui[6]["answer"],
        ui[8]["answer"],
    ]
    result = []
    for i, (exp, value) in enumerate(zip(expected, wire, strict=True)):
        need(
            value == f"{exp['status']}\t{exp['recordStart']}\t{exp['revision']}",
            exp["event"],
        )
        result.append(dict(action=exp["event"], value=value))
        if i in (1, 5):
            result[-1]["classification"] = "derived from readback"
        if i not in (1, 2):
            r = ui[{0: 0, 3: 2, 4: 3, 5: 4, 6: 6, 7: 8}[i]]
            transport = r["state"].split()
            need(
                [int(t) for t in transport[1:3]]
                == [exp["armedTrack"], exp["recordingTrack"]],
                "transport mismatch",
            )
            need(r["storage"].split()[1] == exp["saved"], "Saved value")
            result[-1]["frame"] = int(transport[3])
    return result


if __name__ == "__main__":
    p = Path(sys.argv[1])
    print(json.dumps({**inspect(p), "settings": settings(p)}, indent=2))
