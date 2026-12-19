"""Convert a private, completed take to stereo WAV and Standard MIDI File."""

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import struct
import wave
import numpy as np


def decode(raw):
    a = np.frombuffer(raw, dtype=np.uint8).astype(np.int32)
    e = (a >> 3) & 15
    v = np.where(e, ((a & 7) + 8) << e, (a & 7) * 2)
    return np.where(a & 128, -v, v)


def vlq(n):
    assert 0 <= n < 2**28
    data = [n & 127]
    while n > 127:
        n >>= 7
        data.insert(0, (n & 127) | 128)
    return bytes(data)


def track(name, port, events, length):
    body = b"\0\xff\x03" + vlq(len(name)) + name.encode()
    if port is None:
        body += b"\0\xff\x51\x03\x07\xa1\x20"  # 500,000 us per quarter, 500 ticks = 1 ms ticks
    else:
        body += b"\0\xff\x21\x01" + bytes([port])
    last = 0
    for at, msg in events:
        body += vlq(at - last) + bytes(msg)
        last = at
    body += vlq(length - last) + b"\xff\x2f\x00"
    return b"MTrk" + struct.pack(">I", len(body)) + body


def smf(path, events, length):
    tracks = [track("Time", None, [], length)]
    for port, name in enumerate(["Keys and Sustain", "Panel and Knobs"]):
        notes = [(round(t / 1000), m) for t, p, *m in events if p == port]
        tracks.append(track(name, port, notes, length))
    path.write_bytes(
        b"MThd" + struct.pack(">IHHH", 6, 1, len(tracks), 500) + b"".join(tracks)
    )


def wav(path, hz, data):
    with wave.open(str(path), "wb") as w:
        w.setparams((2, 2, hz, 0, "NONE", ""))
        w.writeframes(np.rint(data).clip(-32768, 32767).astype("<i2").tobytes())


def export(home):
    rows = [
        json.loads(line) for line in (home / "timeline.jsonl").read_text().splitlines()
    ]
    epoch = rows[-1]["startUs"]
    incoming = [e for line in rows for e in line.get("received", [])]
    incoming.extend(rows[-1].get("tail", []))
    mics = np.column_stack(
        [decode((home / f"mic{i}.raw").read_bytes()) for i in [1, 2]]
    )
    length = len(mics) // 8
    assert len(mics) == length * 8 and all(not row.get("dropped") for row in rows)
    # Use the earliest observed arrival offset to preserve intervals on C's
    # clock. This is an estimated alignment. USB and serial are not a shared clock.
    offset = min(
        (
            r["time"] - epoch - e[0]
            for r in rows
            for e in r.get("received", []) + r.get("tail", [])
        ),
        default=0,
    )
    events = [[max(0, t + offset), p, *m] for t, p, *m in incoming]
    midi_length = max([length] + [round(e[0] / 1000) for e in events])
    summary = {
        "durationMs": length,
        "alignment": "estimated us from capture start",
        "columns": ["atUs", "portId", "status", "data1", "data2"],
        "events": events,
    }
    (home / "input.json").write_text(json.dumps(summary, separators=(",", ":")) + "\n")
    smf(home / "input.mid", events, midi_length)
    mix = np.fromfile(home / "mix.raw", dtype="<i2").reshape(-1, 2)
    # The DAC stops accepting data before the mic tail. Keep that alignment
    # in an exact-duration stereo file without repeating a sample.
    tail = length * 48 - len(mix)
    assert 0 <= tail <= 1920
    wav(home / "direct.wav", 48000, np.pad(mix, ((0, tail), (0, 0))))
    # The raw trace retains startup. Remove the initial mic bias transient
    # only in the listening copy. Preserve the A vs B levels and duration.
    clean = mics.astype(float)
    clean[:1440] = 0
    clean[1440:1600] *= np.linspace(0, 1, 160)[:, None]
    clean[-80:] *= np.linspace(1, 0, 80)[:, None]
    gain = 25400 / max(1, np.abs(clean).max())
    wav(home / "room.wav", 8000, clean * gain)
    print(
        home.name,
        len(incoming),
        "events",
        Counter(e[1] for e in incoming),
        length,
        "ms, direct pad",
        tail,
        "frames, mic gain",
        round(gain, 4),
    )


if __name__ == "__main__":
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("take", type=Path, nargs="+")
    for item in parser.parse_args().take:
        export(item)
