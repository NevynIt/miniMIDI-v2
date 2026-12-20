"""Reconcile the R43 board capture with R47, the probe and the readable transcript."""

import json
import re
import statistics
import sys
from pathlib import Path

here = Path(__file__).resolve().parent
out = here / "results"
trial = json.loads((out / "trial.json").read_text())
events = trial["events"]
pairs = sorted(trial["pair_us"])
r47 = [
    json.loads(line)
    for line in (here.parent / "build-r69/score/r47/fixtures/settings.jsonl")
    .read_text()
    .splitlines()
]

# R47's display owner is represented by UART0 in the physical rehearsal.
for row, i in [(0, 14), (2, 19), (3, 21), (4, 24), (6, 30), (7, 33)]:
    expect = r47[row]
    assert events[i][2].split() == [
        str(expect[k]) for k in ("status", "recordStart", "revision")
    ]
assert events[23][2] == events[21][2]
assert events[34][2] == "read\tfirstNote\t3"
assert [e[2] for e in events[79:81]] == ["read\tplay\t4"] * 2
assert events[29][2].startswith("true\t-3\t3\t")
assert int(events[29][2].split()[3]) >= r47[6]["frame"]
assert events[37][2].startswith("false\t3\t-1\t")
before, after = [events[i][2].split() for i in [39, 43]]
assert before[:3] == after[:3] == ["true", "-3", "3"]
assert int(after[3]) > int(before[3]) + 3000
assert events[40:42] == [[p, "exit", "closed"] for p in ["CDC", "UART0"]]
for i in [4, 42, 85]:
    assert events[i][2].startswith("Lua 0 B") and "stack 0 | contexts 0" in events[i][2]
assert [events[i][2] for i in [2, 5, 6, 9, 10, 18, 20, 52, 58, 63]] == [
    "/",
    "42",
    "42",
    "12",
    "23",
    "22",
    "nil",
    "5",
    "nil",
    "82",
]
assert events[45][2] == events[64][2] == "silenced" and events[47][2] == "false"
assert events[67][2] == "interrupted" and events[69][2] == "ERR not enough memory"
assert events[70][2] == "/" and events[71][2] == "42"
lost = int(re.search(r"port 0 dropped (\d+) bytes", events[75][2])[1])
received = int(events[76][2].split()[0])
assert lost > 0 and received + lost == 512 * 192
assert len(pairs) == 64 and pairs[0] > 0 and events[13][2] == "128/128 checked replies"

# Reconstruct bytes written to UART0, including the native status end marker.
total = answers = counter = 0
for port, cmd, reply in events:
    if cmd == "!zero":
        counter = 0
    if cmd == "!probe":
        assert f"rx={counter},0 " in reply and "rx_errors=0,0" in reply
    if port == "Both":
        data = "".join(f"x*100+{i}\n" for i in range(len(pairs)))
        answers += sum(len(f"{2200 + i}\n") for i in range(len(pairs)))
    elif port != "UART0" or cmd.startswith("["):
        continue
    elif cmd == ":status":
        data = ":status\n:pwd\n"
        answers += len("/\n")
    elif cmd == "Ctrl-]":
        data = "\x1d"
    elif cmd.endswith(" [partial]"):
        data = cmd.removesuffix(" [partial]")
    else:
        data = cmd + "\n"
    if port == "UART0" and reply:
        answers += len(reply) + 1
    total += len(data)
    counter += len(data)
startup = (out / "startup.txt").read_text().split("GP0/1 UART, GP4/5/20/21 null")[1]
counts = re.findall(
    r"diag 1 .*'rx': '(\d+)', 'tx': '(\d+)', 'overflow': '(\d+)', 'errors': '(\d+)'",
    startup,
)
assert int(counts[1][0]) - int(counts[0][0]) == answers
assert int(counts[1][1]) - int(counts[0][1]) == total
assert len({r[2:] for r in counts}) == 1
release = (out / "handback.txt").read_text()
assert (
    release.count(
        "49152 flash bytes match, GP18-20 and PIO idle. Heartbeat moved: True"
    )
    == 3
)
assert release.count("GP4-9 and 18-21 outputs disabled") == 3
assert "idle slot 0 bridges off epoch 7481" in release and release.endswith(
    "verified silent release\n"
)

text = [
    "miniMIDI R43 · YD A · 20 Dec 2026 UTC · USB CDC and UART0 115200 8N1",
    "Host > input, device < reply. Tabs separate Lua values. Brackets describe actions.",
    "Status uses a hidden :pwd / marker. Paired requests and the paused output are summarized.",
    "mm.seq.state() returns playing, armed track, recorder, 48 kHz frame, score rows.",
    "Armed -3 and recorder -1 mean none. No audio, storage or update endpoint.",
]
sections = {
    0: "Idle before the UART bridge opens",
    1: "Bridge open · first command without reset",
    5: "Private globals · interleaved fragments and 64 request pairs",
    14: "Disconnect with a partial setting · change it on the peer",
    20: "USB reopened · change again, arm track 3 and try an edit mid-take",
    35: "First note · both interpreters exit while the transport runs",
    45: "Panic and explicit resume",
    52: "CDC closed and reopened mid-!probe · UART session reset",
    60: "CDC reopened · native recovery under load",
    72: "Pause the CDC reader · 98,304 bytes offered",
    77: "CDC reopened · apply a setting and disconnect before its acknowledgement",
    80: "CDC reopened · read the applied state once, then release both workspaces",
}
for i, (p, cmd, reply) in enumerate(events):
    if i in sections:
        text.extend(["", "## " + sections[i]])
    text.append(f"{p} > {cmd}")
    text.extend(f"{p} < {s}" for s in reply.splitlines())
# Plain HTTP text files have no declared charset on the lab server.
transcript = "\n".join(text).replace(" · ", " | ") + "\n"
file = out / "transcript.txt"
if sys.argv[1:] == ["--emit"]:
    file.write_text(transcript)
assert file.read_text() == transcript
print(
    f"R43 matched R47 settings, {total} UART bytes, {received}+{lost} CDC bytes, release verified"
)
print(
    f"64 pair RTT µs, median {statistics.median(pairs)}, p95 {pairs[60]}, max {pairs[-1]}"
)
