"""Generate a reproducible six-port USB MIDI sequence for Prism."""
import json
import sys
from pathlib import Path

events = []
def send(t, port, status, key, value):
    events.append(dict(ms=t, port=port, bytes=[status, key, value]))

for i, (bass, high) in enumerate([(45,64),(48,67),(41,69),(43,71),(45,72),(40,71),(41,69),(43,67),(45,64)]):
    start = 100 + i * 1200
    p, q = (i * 2) % 6 + 1, (i * 2) % 6 + 2
    send(start, p, 176, 74, (28, 68, 109)[i // 3])
    send(start + 24, p, 144, bass, 96)
    send(start + 188, q, 144, high, 77)
    send(start + 360, q, 176, 71, (41, 90, 119)[i % 3])
    send(start + 540, q, 128, high, 0)
    send(start + 700, q, 144, high + 7, 62)
    send(start + 925, q, 144, high + 7, 0)
    send(start + 980, p, 128, bass, 0)
Path(sys.argv[1]).write_text(json.dumps(events, indent=2) + "\n")
