"""One portable listening page with six real RP2040 USB captures and CPU telemetry."""

import base64
import json
import subprocess as sp
from array import array
from pathlib import Path

out = Path("build")
art = Path("artifacts")
src = Path("studio")
summary = json.loads((out / "perform.json").read_text())
tape = bytearray()
tracks = []
for i in [5, 0, 1, 2, 3, 4]:
    raw = (out / f"set-{i}.raw").read_bytes()
    trace = json.loads((out / f"set-{i}.json").read_text())
    report = summary[str(i)]
    assert trace[-1]["maxBlockUs"] == report["maxBlockUs"]
    assert trace[0]["show"][0] == i
    start = len(tape) / 192000
    pcm = array("h", raw)
    first = next(j for j, v in enumerate(pcm) if abs(v) > 80) / 96000
    width = len(pcm) // 180
    bars = [max(map(abs, pcm[j * width : (j + 1) * width])) for j in range(180)]
    prev = [[0, 0], [0, 0]]
    points = []
    for row in trace:
        point = []
        for n in range(2):
            used, total, *_ = row[f"core{n}"]
            point.append(round(100 * (used - prev[n][0]) / max(1, total - prev[n][1]), 1))
            prev[n] = [used, total]
        points.append(point + [sum(row["duet"][2:4]), row["show"][3], row["script"]])
    tracks.append(
        {
            "index": i,
            "start": start,
            "first": round(first, 3),
            "length": len(raw) / 192000,
            "bars": bars,
            "points": points,
            "stats": report,
        }
    )
    tape.extend(raw)
sp.run(
    [
        "ffmpeg",
        "-v",
        "error",
        "-y",
        "-f",
        "s16le",
        "-ac",
        "2",
        "-ar",
        "48000",
        "-i",
        "pipe:0",
        "-c:a",
        "libmp3lame",
        "-b:a",
        "144k",
        out / "Studio.mp3",
    ],
    input=tape,
    check=True,
)
music = base64.b64encode((out / "Studio.mp3").read_bytes()).decode()
js = (src / "perform.js").read_text()
covers = js[js.index("const sets =") : js.index('$("covers").innerHTML')]
screens = [
    base64.b64encode((out / f"studio-{view}.png").read_bytes()).decode()
    for view in ("afterglow", "synth", "sequencer", "patchbay", "lua")
]
page = (
    (src / "tour.html")
    .read_text()
    .replace("/*COVERS*/", covers)
    .replace("RECORDS_JSON", json.dumps(tracks, separators=(",", ":")))
    .replace("MP3_DATA", music)
    .replace("SCREENS_JSON", json.dumps(screens))
)
(art / "Studio.html").write_text(page)
(art / "studio-results.json").write_text(json.dumps(summary, indent=2) + "\n")
print("USB recording", len(tape) / 192000, "seconds", len(page), "characters")
