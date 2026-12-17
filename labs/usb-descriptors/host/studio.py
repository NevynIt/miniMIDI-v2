"""Measure the live DSP-VM instrument and mono effects through the physical USB device."""

import argparse
import array
import hashlib
import json
import math
import platform
import subprocess
import sys
import time
import wave
from contextlib import ExitStack
from datetime import UTC, datetime
from pathlib import Path

from console import Console
from run import ROOT, cpu

RATE = 48000
CHORD = [48, 55, 59, 64, 69, 74]
PCM = [
    "-q",
    "-t",
    "raw",
    "-f",
    "S16_LE",
    "-c",
    "4",
    "-r",
    str(RATE),
]
AUDIO = [
    *PCM,
    "--period-size=48",
    "--buffer-size=1536",
]


def midi(board, cable, pitches, on, channel=1):
    """Send via ALSA RawMIDI, exactly like an external host application."""
    if (
        type(cable) is not int
        or not 1 <= cable <= 6
        or type(on) is not bool
        or not isinstance(pitches, list)
        or not 1 <= len(pitches) <= 6
        or any(type(n) is not int or not 0 <= n < 128 for n in pitches)
    ):
        raise ValueError("Invalid MIDI event")
    status = (0x90 if on else 0x80) + channel - 1
    data = bytes(x for n in pitches for x in (status, n, 96 if on else 0))
    subprocess.run(
        ["amidi", "-p", board["pcm"] + "," + str(cable - 1), "-S", data.hex(" ")],
        check=True,
        timeout=2,
        capture_output=True,
    )


def samples(data):
    result = array.array("h", data)
    if sys.byteorder != "little":
        result.byteswap()
    return result


def pcm(data):
    if sys.byteorder == "little":
        return data.tobytes()
    copy = data[:]
    copy.byteswap()
    return copy.tobytes()


def voice():
    with wave.open(str(ROOT / "artifacts/phrase.wav"), "rb") as wav:
        if (wav.getframerate(), wav.getnchannels(), wav.getsampwidth()) != (RATE, 1, 2):
            raise ValueError("Expected 48 kHz mono PCM16")
        return samples(wav.readframes(wav.getnframes()))


def route(mono):
    data = array.array("h", [0]) * (4 * len(mono))
    data[2::4] = mono
    return pcm(data)


def stimulus():
    signal = array.array("h", [0]) * (4 * RATE)
    signal[:8] = array.array("h", [9, 128, -73, 229, -91, 405, -267, 0])
    for n in range(2400, 19200):
        signal[n] = round(10000 * math.sin(2 * math.pi * 700 * n / RATE))
    speech = voice()
    signal[21600 : 21600 + len(speech)] = speech
    return signal


def tone(data, hz):
    # Goertzel magnitude expressed in PCM counts.
    coeff = 2 * math.cos(2 * math.pi * hz / RATE)
    s1 = s2 = 0.0
    for x in data:
        s1, s2 = x + coeff * s1 - s2, s1
    return round(2 * math.sqrt(max(0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) / len(data), 1)


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def preview(capture, output):
    """Make a mono audition file from the actual dry, wet and instrument channels."""
    with wave.open(str(capture), "rb") as source:
        lanes = samples(source.readframes(4 * RATE))
    with wave.open(str(output), "wb") as target:
        target.setparams((1, 2, RATE, 0, "NONE", ""))
        for lane in (3, 2, 0):
            # Skip the calibration tone for the two speech excerpts.
            start = 21600 if lane else 0
            target.writeframes(pcm(lanes[4 * start + lane :: 4]))


def verify(raw, reference, seconds, mask, pitches, out):
    audio = samples(raw)
    dry = pcm(audio[(3 if mask & 6 else 2) :: 4])
    pos = dry.find(pcm(reference[:256]))
    require(pos >= 0 and pos % 2 == 0, "Dry USB return marker missing")
    offset = pos // 2
    n = seconds * RATE
    require(dry[pos : pos + n * 2] == pcm(reference[:n]), "Dry playback return mismatch")
    block = audio[offset * 4 : (offset + n) * 4]
    synth = block[0::4]
    wet = block[2::4]
    require(synth == block[1::4], "Stereo Keys return differs")
    notepeaks = [tone(synth[7200:14400], 440 * 2 ** ((note - 69) / 12)) for note in pitches]
    require(
        min(notepeaks) > 50 if pitches else not any(synth), "Missing note or unexpected synth audio"
    )
    strikes = 0
    if pitches:
        for i in range(2 * seconds):
            start = i * (RATE // 2)
            notes = [p + (0 if i % 4 in (0, 3) else 5) for p in pitches]
            window = synth[start + 7200 : start + 14400]
            require(
                all(tone(window, 440 * 2 ** ((p - 69) / 12)) > 50 for p in notes),
                f"Missing pitch in chord {i + 1}",
            )
            strikes += len(notes)
    center, lower, upper = [tone(wet[4800:16800], f) for f in (700, 614, 786)]
    if mask & 2:
        require(
            min(lower, upper) > 500 and center < max(lower, upper) / 4, "Robot sidebands missing"
        )
    else:
        require(center > 500, "700 Hz input missing")
    tail = max(map(abs, wet[158400:177600]))
    require(tail > 5 if mask & 4 else tail == 0, "Unexpected reverb tail")
    peak = max(map(abs, block))
    require(peak < 32767, "Output clipped")
    if out:
        with wave.open(str(out), "wb") as w:
            w.setparams((4, 2, RATE, 0, "NONE", ""))
            w.writeframes(pcm(block[: 4 * 4 * RATE]))
        preview(out, out.with_name("demo.wav"))
    return {
        "dryFrames": n,
        "pitchesChecked": strikes,
        "noteAmplitudes": notepeaks,
        "carrier700Hz": center,
        "sidebands614and786Hz": [lower, upper],
        "tailPeak": tail,
        "peak": peak,
    }


def trial(c, mask, voices, seconds, out=None):
    """Equal duplex traffic on every trial. Alternate chords twice per second."""
    require(not c.send("status")["streams"], "Close audio streams before testing")
    c.send("quiet")
    c.send("depth 3")
    c.send("loop 1")
    c.send(f"patch {mask} 1")
    pitches = CHORD[:voices]
    reference = (stimulus() * (seconds // 4 + 2))[: RATE * seconds + 31200]
    playback = ROOT / "build/studio.raw"
    recorded = ROOT / "build/studio-return.raw"
    playback.write_bytes(route(reference))
    device = ["-D", c.board["pcm"]]
    with ExitStack() as stack:

        def spawn(command, output):
            proc = stack.enter_context(
                subprocess.Popen(command, stdout=output, stderr=subprocess.PIPE)
            )
            stack.callback(proc.kill)
            return proc

        rec = spawn(
            ["arecord", *device, *AUDIO, "-d", str(seconds + 1)],
            stack.enter_context(recorded.open("wb")),
        )
        time.sleep(0.06)
        play = spawn(["aplay", *device, *AUDIO, str(playback)], subprocess.DEVNULL)
        time.sleep(0.08)
        require(c.send("status")["streams"] == 3, "Duplex did not start")
        c.send("clear")
        time.sleep(0.01)
        start = time.monotonic()

        def until(t):
            time.sleep(max(0, start + t - time.monotonic()))

        for i in range(seconds * 2):
            until(i / 2)
            if pitches:
                chord = [p + (0 if i % 4 in (0, 3) else 5) for p in pitches]
                midi(c.board, 1, chord, True)
                until(i / 2 + 0.36)
                midi(c.board, 1, chord, False)
            if i % 2 == 1:
                until((i + 1) / 2 - 0.005)
                state = c.send("status")
        for proc in (play, rec):
            _, err = proc.communicate(timeout=3)
            require(not proc.returncode and not err, "ALSA error " + err.decode())
    after = c.send("status")
    c.send("quiet")
    measurement = verify(recorded.read_bytes(), reference, seconds, mask, pitches, out)
    require(
        state["studio"][:2] == [mask, 1] and state["studio"][3:] == [voices, 4 * seconds * voices],
        f"Unexpected studio counters {state['studio']}",
    )
    require(state["streams"] == 3 and state["load"] == [0, 0], "Missing real-time workload")
    result = {
        "seconds": seconds,
        "mask": mask,
        "voices": voices,
        "avg": [cpu(state, i) for i in range(2)],
        "peak": [state["core" + str(i)][2] / 10 for i in range(2)],
        "pico": state,
        "afterStop": after,
        "audio": measurement,
        "passed": not any(state[k] for k in ("miss", "under", "over", "drops", "late", "bad")),
    }
    print(
        f"{voices} notes, mask {mask}, {seconds}s  avg {result['avg']} peak {result['peak']} max {state['maxBlockUs']} us, {state['miss']} misses, passed {result['passed']}",
        flush=True,
    )
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seconds", type=int, default=5, choices=range(4, 61), metavar="N")
    parser.add_argument("--combined", type=int, default=60, choices=range(4, 601), metavar="N")
    parser.add_argument("--out", type=Path, default=ROOT / "build/studio-results")
    args = parser.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    with Console() as c:
        initial = c.send("status")
        require(
            "studio" in initial and initial["channels"] == 4 and not initial["streams"],
            "Use the 4x4 instrument firmware and close existing streams",
        )
        data = {
            "board": c.board,
            "date": datetime.now(UTC).isoformat(),
            "kernel": platform.release(),
            "local_uf2_sha256": hashlib.sha256(
                (ROOT / "build/pico/mm_usb.uf2").read_bytes()
            ).hexdigest(),
            "period": 48,
            "buffer": 1536,
            "depth": 3,
            "chord": CHORD,
            "trials": [],
        }
        try:
            for mask, voices in [(0, 0), (1, 1), (1, 3), (1, 6), (2, 0), (4, 0), (6, 0), (7, 6)]:
                data["trials"].append(
                    trial(
                        c,
                        mask,
                        voices,
                        args.combined if mask == 7 else args.seconds,
                        args.out / "studio.wav" if mask == 7 else None,
                    )
                )
                (args.out / "studio.json").write_text(json.dumps(data, indent=2) + "\n")
        finally:
            c.send("quiet")
    return 0 if all(row["passed"] for row in data["trials"]) else 1


if __name__ == "__main__":
    sys.exit(main())
