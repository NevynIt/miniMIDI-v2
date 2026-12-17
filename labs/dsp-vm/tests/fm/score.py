"""Generate a one-minute six-port instrument exercise, starting with a short piece."""
import json
import sys
from pathlib import Path

events = []


def event(ms, port, status, a, b):
    events.append(dict(ms=ms, port=port, bytes=[status, a, b]))


chords = [
    [45, 52, 59, 60, 67, 76],
    [41, 48, 57, 60, 67, 74],
    [48, 55, 59, 64, 71, 79],
    [43, 50, 57, 59, 67, 74],
    [38, 45, 53, 60, 64, 72],
    [40, 47, 56, 62, 71, 76],
    [45, 52, 59, 60, 67, 76],
    [41, 48, 57, 60, 67, 79],
    [36, 48, 55, 64, 71, 74],
]
for i in range(30):
    start = 80 + i * 1980
    notes = chords[i % len(chords)]
    algorithm = [5, 1, 32][(i // 3) % 3]
    event(start, 1, 176, 20, algorithm)
    event(start + 10, 2, 176, 74, (56, 80, 103)[i % 3])
    for j, note in enumerate(notes):
        event(start + 30 + (88 if i < 9 else 8) * j, j + 1, 144, note, (95, 78, 82, 71, 79, 91)[j])
    event(start + 880, 4, 176, 74, 120)
    event(start + 1270, 5, 176, 74, 34)
    for j, note in enumerate(notes):
        event(start + 1660 + 8*j, j + 1, 128 if i % 2 else 144, note, 0)
Path(sys.argv[1]).write_text(json.dumps(events, indent=2) + "\n")
