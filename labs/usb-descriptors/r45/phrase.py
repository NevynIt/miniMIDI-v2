"""Private SMF alongside the exact arrival CSV. mido 1.3.3, file I/O only."""

import csv
from pathlib import Path
import sys
import mido
from analyze import require


def render(path):
    dest = path.with_suffix(".mid")
    require(not path.parent.stat().st_mode & 0o077, "Private directory required")
    with path.open() as f:
        rows = [{k: int(v) for k, v in row.items()} for row in csv.DictReader(f)]
    require(rows and rows[0]["time_us"] == 0, "Expected a relative note trace")
    # 120 bpm, 100 microseconds per tick. Round absolute time to avoid drift.
    midi = mido.MidiFile(type=0, ticks_per_beat=5000)
    track = midi.add_track()
    track.append(mido.MetaMessage("set_tempo", tempo=500000))
    tick = 0
    mode = None
    for row in rows:
        t = (row["time_us"] + 50) // 100
        delta = t - tick
        require(
            delta >= 0 and row["cin"] in [8, 9] and row["status"] >> 4 == row["cin"],
            "Note packets only",
        )
        if mode != row["busy"]:
            mode = row["busy"]
            track.append(
                mido.MetaMessage(
                    "marker", text="Busy pads" if mode else "Idle pads", time=delta
                )
            )
            delta = 0
        track.append(
            mido.Message.from_bytes(
                [row["status"], row["key"], row["value"]], time=delta
            )
        )
        tick = t
    with dest.open("xb") as f:
        midi.save(file=f)
    parsed = mido.MidiFile(dest)
    require(parsed.type == 0 and parsed.ticks_per_beat == 5000, "MIDI format")
    index = tick = 0
    for message in parsed.tracks[0]:
        tick += message.time
        if message.is_meta:
            continue
        row = rows[index]
        require(
            message.bytes() == [row["status"], row["key"], row["value"]]
            and abs(100 * tick - row["time_us"]) <= 50,
            "MIDI round trip",
        )
        index += 1
    require(index == len(rows), "Missing MIDI events")
    print(dest.name, index, "events verified, timing error <=50 us")


if __name__ == "__main__":
    for name in sys.argv[1:]:
        render(Path(name))
