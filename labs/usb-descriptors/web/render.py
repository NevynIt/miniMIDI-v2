"""Rebuild web previews from the public desk and the R29 / R84 reference players.
Run from the lab root. No recording, USB client, physical output or private input.
"""

import base64
import json
import re
import subprocess
import tempfile
import wave
from hashlib import sha256
from pathlib import Path

out = Path("web/audio")
out.mkdir(exist_ok=True)


def encode(name, data, *inputs, seconds=None):
    fades = []
    if seconds:
        fades = [
            "-t",
            str(seconds),
            "-af",
            f"afade=t=in:d=0.02,afade=t=out:st={seconds - 0.25}:d=0.24",
        ]
    subprocess.run(
        [
            "ffmpeg",
            "-v",
            "error",
            "-y",
            *inputs,
            "-i",
            "pipe:0",
            *fades,
            "-map_metadata",
            "-1",
            "-c:a",
            "libmp3lame",
            "-b:a",
            "96k",
            str(out / name),
        ],
        input=data,
        check=True,
    )


# Render the original two minutes from the published score and edit positions.
report = json.loads(Path("r29/results/take.json").read_text())
c = report["stats"][2]
with tempfile.TemporaryDirectory() as work:
    take = Path(work) / "output"
    subprocess.run(
        [
            "build/r29/host/hub_program",
            str(report["seconds"]),
            str(c["edit"]),
            str(c["undo"]),
            take,
        ],
        check=True,
    )
    data = take.read_bytes()
    assert sha256(data).hexdigest() == report["takeSha256"]
    samples = b"".join(data[p + 8 : p + 72] for p in range(0, len(data), 72))
    assert len(samples) == 120 * 48000 * 2
    encode("afterglow.mp3", samples, "-f", "s16le", "-ar", "48000", "-ac", "1")

# Keep sample-exact offsets for scrubbing across control disconnects.
info = json.loads(Path("r84/results/summary.json").read_text())
pcm = subprocess.check_output(["build/r84/reference"])[: info["played"] * 4]
assert sha256(pcm).hexdigest() == info["pcmSHA256"]
with wave.open(str(out / "glass.wav"), "wb") as w:
    w.setparams((2, 2, 48000, 0, "NONE", "NONE"))
    w.writeframes(pcm)

# Actual RP2040 recordings, indexed by cover ID, independent of tape order.
tour = Path("artifacts/Studio.html").read_text()
mp3 = base64.b64decode(re.search('src="data:audio/mpeg;base64,([^"]+)', tour)[1])
for track in json.loads(re.search("const tape = (.*);", tour)[1]):
    encode(f"set{track['index']}.mp3", mp3, "-ss", str(track["start"] + 1), seconds=6)

# The standalone Solo control page works before a USB device is attached.
pcm = Path("build/r88/test.s16").read_bytes()
expected = json.loads(Path("r88/results/sizes.json").read_text())
assert len(pcm) == 96000 and sha256(pcm).hexdigest() == expected["mono"]["sha256"]
with wave.open(str(out / "solo.wav"), "wb") as w:
    w.setparams((1, 2, 48000, 0, "NONE", "NONE"))
    w.writeframes(pcm)
