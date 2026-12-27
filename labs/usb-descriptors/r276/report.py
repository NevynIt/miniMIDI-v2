"""Offline R276 acceptance. No probe or USB imports."""

import hashlib, json, struct, statistics, subprocess
from pathlib import Path

src = Path(__file__).resolve().parent
r = src / "results"
subprocess.run(["sha256sum", "-c", "--quiet", "SHA256SUMS"], cwd=r, check=True)
assert __debug__
fields = "irq irqCycles irqMax tasks taskCycles taskMax gap pb pbMax late miss bad midi cdc msc mounts us errors span".split()
rows = [
    dict(zip(fields, x))
    for x in struct.iter_unpack("<19I", (r / "rows.bin").read_bytes())
]


def total(k, x=rows):
    return sum(i[k] for i in x)


def summary(k, x=rows):
    a = sorted(i[k] for i in x)
    return dict(min=a[0], median=statistics.median(a), max=a[-1], spread=a[-1] - a[0])


assert len(rows) == 100 and total("mounts") == 2
for i, x in enumerate(rows):
    assert (
        x["pb"] == 300
        and x["miss"] == x["bad"] == x["errors"] == 0
        and x["span"] < 96000
    )
    assert abs(x["us"] - (i + 1) * 200000) < 100
    assert x["span"] >= x["pbMax"] and x["span"] >= x["late"]
host = json.loads((r / "host.json").read_text())
assert len(host) == 2 and host[0]["address"] != host[1]["address"]
sessions = []
for j, h in enumerate(host):
    assert h["interfaces"] == [
        [0, 2, [129]],
        [1, 10, [2, 130]],
        [2, 8, [3, 131]],
        [3, 1, []],
        [4, 1, [4, 132]],
    ]
    x = rows[50 * j : 50 * (j + 1)]
    assert total("mounts", x) == 1
    s = dict(address=h["address"])
    assert [l["ep"] for l in h["streams"]] == [2, 3, 4]
    for lane in h["streams"]:
        ep = lane["ep"]
        times = lane["times"]
        n = len(times)
        assert lane["error"] is None and n >= 1000 and times[-1][0] > 4700000000
        assert all(t >= 0 and d > 0 for t, d in times)
        name = {2: "cdc", 3: "msc", 4: "midi"}[ep]
        amount = n * {2: 64, 3: 2048, 4: 16}[ep]
        assert total(name, x) >= amount if ep == 3 else total(name, x) == amount
        s[name] = dict(
            transactions=n,
            verified=amount,
            zlp=lane["zlp"],
            minUs=min(d for _, d in times) / 1000,
            medianUs=statistics.median(d for _, d in times) / 1000,
            maxUs=max(d for _, d in times) / 1000,
        )
    sessions.append(s)


def cpu(x):
    span = len(x) * 28800000
    return {
        "bins": len(x),
        "irqPercent": total("irqCycles", x) * 100 / span,
        "taskPercent": total("taskCycles", x) * 100 / span,
        "combinedPercent": (total("irqCycles", x) + total("taskCycles", x))
        * 100
        / span,
    }


mixed = [x for x in rows if x["midi"] and x["cdc"] and x["msc"]]
assert len(mixed) >= 46


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


profile = dict(
    schema="miniMIDI.usb-device/1",
    round="R276",
    strict=False,
    iso=False,
    mhz=144,
    frames=32,
    rate=48000,
    deadline=96000,
    device="A1257247063E2178",
    binary=(src / "approved.sha256").read_text().strip(),
    trace=digest(r / "rows.bin"),
    host=digest(r / "host.json"),
    status="measured mixed pass; explicit MSC reset and clear-halt recovery failed in a separate trial",
    totals={
        k: total(k) for k in "pb miss bad errors midi cdc msc irq tasks mounts".split()
    },
    cycles={k: summary(k) for k in "irqMax taskMax gap pbMax late span".split()},
    cpuAll=cpu(rows),
    cpuMixed=cpu(mixed),
    cpuBusiest=cpu([max(rows, key=lambda x: x["taskCycles"] + x["irqCycles"])]),
    sessions=sessions,
)
assert "restored context and both SRAM windows" in (r / "run.log").read_text()
for expected in [
    "rev=6 uid=A1257247063E2178 audio_oe=0 sd_oe=0",
    "playing=0",
    "alt=0",
    "mute=1",
    "pong r280 50447350C057631C",
    "SWD deselected, bridges off",
]:
    assert expected in (r / "handback.txt").read_text()
for k in ("totals", "cycles", "cpuAll", "cpuMixed", "cpuBusiest", "sessions"):
    print(k, profile[k])
(src / "profile.json").write_text(json.dumps(profile, indent=2) + "\n")
(src / "trace.html").write_text(
    (src / "page.in")
    .read_text()
    .replace("TRACE_DATA", json.dumps([rows, profile], separators=(",", ":")))
)
