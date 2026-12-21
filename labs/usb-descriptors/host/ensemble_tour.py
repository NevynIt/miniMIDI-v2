"""Package an offline player with the measured board CPU counters and original screenshots."""

import json
import subprocess as sp
import wave
from array import array
from base64 import b64encode
from pathlib import Path
from pages import decorate

out = Path("build")
art = Path("artifacts")
with wave.open(str(out / "first-light.wav")) as audio:
    assert audio.getnchannels() == 2 and audio.getframerate() == 48000
    pcm = array("h", audio.readframes(audio.getnframes()))
    start = next(i for i, sample in enumerate(pcm) if abs(sample) > 100) / 96000
    step = len(pcm) // 180
    bars = [round(max(map(abs, pcm[i * step : (i + 1) * step])) / 32768, 3) for i in range(180)]
sp.run(
    [
        "ffmpeg",
        "-v",
        "error",
        "-y",
        "-i",
        out / "first-light.wav",
        "-codec:a",
        "libmp3lame",
        "-b:a",
        "192k",
        art / "first-light.mp3",
    ],
    check=True,
)
results = (out / "ensemble-results.json").read_bytes()
s = json.loads(results)
last = s[-1]
assert not any(last[k] for k in ("miss", "over", "under", "bad", "drops", "late"))
(art / "ensemble-results.json").write_bytes(results)
points = []
previous = [[0, 0], [0, 0]]
for row in s:
    point = [round(start + row["elapsed"], 3)]
    for i in (0, 1):
        active, total, *_ = row[f"core{i}"]
        point.append(round(100 * (active - previous[i][0]) / (total - previous[i][1]), 1))
        previous[i] = [active, total]
    point.extend([row["seq"][7] if row["seq"][1] else -1, row["fx"][0]])
    points.append(point)
take = {
    "bars": bars,
    "points": points,
    "avg": last["cpuPercent"],
    "worst": last["maxBlockUs"],
    "start": start,
}
html = (
    Path("ensemble/tour.html")
    .read_text()
    .replace("/*DATA*/ null", json.dumps(take, separators=(",", ":")))
)
for name, path in [("audio", art / "first-light.mp3")] + [
    (tab, out / ("ensemble-" + tab + ".png")) for tab in ("synth", "sequencer", "patchbay", "lua")
]:
    html = html.replace("@" + name + "@", b64encode(path.read_bytes()).decode())
(art / "First-Light.html").write_text(decorate(html, "tour"))
