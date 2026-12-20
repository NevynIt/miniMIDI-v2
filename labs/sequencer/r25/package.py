"""Verify the encoded stems independently, then make one private listening kit."""
from array import array
import csv
import hashlib
import json
from pathlib import Path
import subprocess
import wave
import zipfile

out = Path("build/r25")
original = Path("r24/fixtures")
report = json.loads((out / "comparison.json").read_text())
frames, rate = report["frames"], report["hz"]
mixes = []
for label, result in report["outputs"].items():
    terms = array("i", [0]) * (frames * 2)
    for entry in result["wav"]:
        filename = f"{label}/{entry['name']}.wav"
        file = out / "native" / filename
        for driver in ("native", "wasm"):
            assert hashlib.sha256((out / driver / filename).read_bytes()).hexdigest() == entry["sha256"]
        with wave.open(str(file), "rb") as wav:
            assert (wav.getframerate(), wav.getnchannels(), wav.getsampwidth()) == (rate, 2, 2)
            assert wav.getnframes() == frames
            pcm = array("h", wav.readframes(frames))
        sign = -1 if entry["name"] == "mix" else 1
        if sign < 0:
            mixes.append(pcm)
        for i, value in enumerate(pcm):
            terms[i] += sign * value
    assert min(terms) == max(terms) == 0, label
    print(label, "six decoded WAVs sum to the stereo mix")

# A short comparison of the same two bars, with a half-second pickup.
excerpt = array("h")
for index, source in enumerate(mixes):
    if index:
        excerpt.extend(array("h", [0]) * (2 * rate * 4 // 10))
    clip = source[168000*2:422400*2]
    for i in range(480):
        for ch in range(2):
            clip[2*i+ch] = round(clip[2*i+ch] * i/480)
            clip[-2*i-ch-1] = round(clip[-2*i-ch-1] * i/480)
    excerpt.extend(clip)
assert len(excerpt) == 2 * rate * 11
with wave.open(str(out / "Glass-Felt.wav"), "wb") as w:
    w.setparams((2, 2, rate, 0, "NONE", "NONE"))
    w.writeframes(excerpt.tobytes())
subprocess.run(["ffmpeg","-v","error","-nostdin","-y","-i",str(out/"Glass-Felt.wav"),
                "-codec:a","libmp3lame","-b:a","224k","-metadata","title=Afterimage · Glass then Felt",
                str(out/"Glass-Felt.mp3")],check=True)

# Give a musician the literal edit too. Take the replacement from the rendered trace.
with (original / "take.csv").open() as stream:
    rows = list(csv.DictReader(stream))
with (out / "events.csv").open() as stream:
    changes = {r["id"]:r["valueB"] for r in csv.DictReader(stream) if r["value"] != r["valueB"]}
assert changes == {"13": "10"}
with (out / "felt.csv").open("w") as stream:
    export = csv.DictWriter(stream, fieldnames=list(rows[0]), lineterminator="\n")
    export.writeheader()
    for row in rows:
        row["value"] = changes.get(row["id"], row["value"])
        export.writerow(row)

archive = out / "Afterimage.zip"
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=5) as z:
    for label, result in report["outputs"].items():
        for entry in result["wav"]:
            name = label + "/" + entry["name"] + ".wav"
            z.write(out/"native"/name, name)
    z.write(original/"start.json", "start.json")
    z.write(original/"take.csv", "A-Glass/take.csv")
    z.write(out/"felt.csv", "B-Felt/take.csv")
    for name in ("Afterimage-AB.html","Glass-Felt.mp3","events.csv","comparison.json","timing.json"):
        z.write(out/name, name)
    z.writestr("READ ME.txt", """Afterimage  /  miniMIDI  /  R25

Open Afterimage-AB.html locally. Choose Loop bars 3–4, press Play and switch A or B.
Glass-Felt.mp3 plays the same passage twice. Glass first, Felt at 5.70 seconds.

The two folders hold full mixes and six aligned stereo stems each. In a DAW,
start all six at zero and set unity gain. Mute mix.wav when using the stems.
Keys A and B label the two buses. Each performance uses both. Room and Echo
are the isolated returns. The bass and bell have their own tracks.

48 kHz, 16-bit stereo, 883200 frames. The original snapshot is start.json.
Only row 13 in take.csv changes. At frame 192000, B keeps Felt in slot 1.
Guest MIDI program 42 stays put. See events.csv for both delivery traces.
Times are frames from the beginning of the take. Saved onFrame values are
absolute from before the take, which starts at 96000.

These are synthesized offline reference sounds for the captured gestures.
The held voices were warmed from their recorded onset times. There is no
hardware recording. Native and WASM produced identical WAVs.
""")
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None
print(archive, archive.stat().st_size, "bytes")
