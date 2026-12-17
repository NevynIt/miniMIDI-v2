"""Record hardware capture, measure pitch per channel, and retain a replayable WAV."""

import argparse
import json
import subprocess
import sys
import wave
from array import array
from pathlib import Path

from console import Console

ROOT = Path(__file__).resolve().parents[1]
PITCH = [220, 330, 440, 550]


def analyze(samples):
    if not samples:
        raise ValueError("Empty audio")
    # First/last positive zero crossings suppress the sub-period bias of a count.
    edges = [i for i in range(1, len(samples)) if samples[i - 1] <= 0 < samples[i]]
    hz = 48000 * (len(edges) - 1) / (edges[-1] - edges[0]) if len(edges) >= 2 else 0
    return {"hz": round(hz, 2), "peak": max(map(abs, samples)), "wave": list(samples[:600])}


def capture(console, output, seconds=2):
    state = console.send("status")
    channels = state["channels"]
    subprocess.run(
        [
            "arecord",
            "-q",
            "-D",
            console.board["pcm"],
            "-f",
            "S16_LE",
            "-c",
            str(channels),
            "-r",
            "48000",
            "-d",
            str(seconds),
            "-t",
            "wav",
            str(output),
        ],
        check=True,
        timeout=seconds + 5,
    )
    with wave.open(str(output), "rb") as wav:
        if (wav.getframerate(), wav.getsampwidth(), wav.getnchannels()) != (48000, 2, channels):
            raise ValueError("Unexpected capture format")
        frames = wav.getnframes()
        data = array("h", wav.readframes(frames))
        if sys.byteorder != "little":
            data.byteswap()
    # Ignore startup for the pitch and waveform, but check silence across the entire file.
    results = []
    for i in range(channels):
        samples = data[i::channels]
        result = analyze(samples[4800:])
        result["peak"] = max(map(abs, samples))
        results.append(result)
    return {"frames": frames, "channels": results}


def tones(console, output, seconds=2):
    n = console.send("status")["channels"]
    console.send("quiet")
    for ch, hz in enumerate(PITCH[:n], 1):
        console.send(f"tone {ch} {hz}")
    console.send("tones " + str((1 << n) - 1))
    try:
        result = capture(console, output, seconds)
    finally:
        console.send("quiet")
    result["passed"] = result["frames"] == 48000 * seconds and all(
        abs(v["hz"] - ref) < 0.2 for v, ref in zip(result["channels"], PITCH)
    )
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "build/tones.wav")
    parser.add_argument("--seconds", type=int, default=2, choices=range(1, 61))
    args = parser.parse_args()
    with Console() as console:
        result = tones(console, args.output, args.seconds)
    for channel in result["channels"]:
        del channel["wave"]
    print(json.dumps(result))
    sys.exit(0 if result["passed"] else 1)
