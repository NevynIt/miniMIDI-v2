"""Inject MIDI and PCM into an engine build. Save the real Pico return and load counters."""

import argparse
import array
import json
import math
import subprocess
import time
import wave
from contextlib import ExitStack
from itertools import pairwise
from pathlib import Path

from console import Console
from run import ROOT, cpu
from studio import CHORD, RATE, pcm, samples, tone


def schedule(events, ports, seconds):
    """Validate all events before changing device state. One channel message per event."""
    result = []
    last = -1
    if not isinstance(events, list):
        raise TypeError("Expected a JSON event list")
    for e in events:
        if not isinstance(e, dict):
            raise TypeError("Expected ms, port and bytes for each MIDI event")
        ms, port, data = e.get("ms"), e.get("port"), e.get("bytes")
        if (
            type(ms) is not int
            or not 0 <= ms < seconds * 1000
            or ms < last
            or type(port) is not int
            or not 1 <= port <= ports
            or not isinstance(data, list)
            or not data
            or not all(type(v) is int for v in data)
            or not 128 <= data[0] < 240
            or len(data) != (2 if 192 <= data[0] < 224 else 3)
            or any(not 0 <= b <= 127 for b in data[1:])
        ):
            raise ValueError(f"Bad timing, port or MIDI channel message {e}")
        last = ms
        result.append((ms, port, bytes(data)))
    return result


def demo(port):
    return [
        {"ms": ms, "port": port, "bytes": data}
        for ms, data in [
            (100, [176, 74, 127]),
            (100, [176, 7, 127]),
            (120, [144, 60, 96]),
            (600, [176, 74, 0]),
            (600, [176, 7, 0]),
            (750, [128, 60, 0]),
            (1100, [176, 74, 127]),
            (1100, [176, 7, 127]),
            (1200, [144, 67, 72]),
            (1550, [144, 67, 0]),
        ]
    ]


def chord(ports):
    return [
        {"ms": ms + 25 * i, "port": i % ports + 1, "bytes": [status, note + shift, velocity]}
        for ms, status, shift, velocity in [
            (60, 144, 0, 96),
            (720, 128, 0, 0),
            (1100, 144, 5, 84),
            (1510, 144, 5, 0),
        ]
        for i, note in enumerate(CHORD)
    ]


def stimulus(source, channels, lane, seconds, silent):
    if not 1 <= lane <= channels:
        raise ValueError("Input lane outside the board profile")
    frames = RATE * seconds
    audio = array.array("h", [0]) * (frames * channels)
    if silent:
        return pcm(audio)
    if source:
        with wave.open(str(source), "rb") as wav:
            n = wav.getnchannels()
            if (wav.getframerate(), wav.getsampwidth()) != (RATE, 2) or n + lane - 1 > channels:
                raise ValueError("Use 48 kHz PCM16 WAV with enough free playback lanes")
            raw = samples(wav.readframes(frames))
            for c in range(n):
                audio[lane - 1 + c : len(raw) // n * channels : channels] = raw[c::n]
    else:
        tone = array.array(
            "h", (round(4096 * math.sin(2 * math.pi * 440 * i / RATE)) for i in range(RATE))
        )
        audio[lane - 1 :: channels] = tone * seconds
    return pcm(audio)


def run(c, audio, events, channels, seconds, folder):
    device = [
        "-D",
        c.board["pcm"],
        "-q",
        "-t",
        "raw",
        "-f",
        "S16_LE",
        "-c",
        str(channels),
        "-r",
        str(RATE),
        "--period-size=48",
        "--buffer-size=1536",
    ]
    # Leave capture running around the playback window. Clear counters only after priming.
    playback = folder / "playback.raw"
    recorded = folder / "return.raw"
    playback.write_bytes(
        bytes(int(0.2 * RATE) * channels * 2) + audio + bytes(int(0.4 * RATE) * channels * 2)
    )
    sent = []
    with ExitStack() as stack:

        def spawn(command, out):
            p = stack.enter_context(subprocess.Popen(command, stdout=out, stderr=subprocess.PIPE))
            stack.callback(p.kill)
            return p

        rec = spawn(
            ["arecord", *device, "-d", str(seconds + 1)], stack.enter_context(recorded.open("wb"))
        )
        time.sleep(0.06)
        play = spawn(["aplay", *device, str(playback)], subprocess.DEVNULL)
        start = time.monotonic() + 0.2
        time.sleep(0.09)
        primed = c.send("status")
        if primed["streams"] != 3:
            raise RuntimeError("Could not start duplex audio")
        if primed["engine"][3]:
            raise RuntimeError("Engine fault during startup")
        c.send("clear")
        for ms, port, data in events:
            time.sleep(max(0, start + ms / 1000 - time.monotonic()))
            actual = round((time.monotonic() - start) * 1000, 2)
            subprocess.run(
                ["amidi", "-p", c.board["pcm"] + "," + str(port - 1), "-S", data.hex(" ")],
                check=True,
                timeout=2,
                capture_output=True,
            )
            sent.append({"ms": ms, "sentMs": actual, "port": port, "bytes": list(data)})
        time.sleep(max(0, start + seconds + 0.12 - time.monotonic()))
        state = c.send("status")
        for p in (play, rec):
            _, err = p.communicate(timeout=3)
            if p.returncode or err:
                raise RuntimeError("ALSA error " + err.decode())
    raw = recorded.read_bytes()
    with wave.open(str(folder / "return.wav"), "wb") as w:
        w.setparams((channels, 2, RATE, 0, "NONE", ""))
        w.writeframes(raw)
    return state, sent, samples(raw)


def check_return(audio, channels, test, port):
    # Check sustained regions, away from host scheduling and stream startup jitter.
    def window(lane, start, end):
        return audio[
            int((start + 0.26) * RATE) * channels + lane : int((end + 0.26) * RATE)
            * channels : channels
        ]

    checks = {}
    if test == "keys":
        checks["stereo"] = audio[0::channels] == audio[1::channels]
        for shift, start in [(0, 0.33), (5, 1.3)]:
            chord_audio = window(0, start, start + 0.15)
            checks[f"chord+{shift}"] = all(
                tone(chord_audio, 440 * 2 ** ((note + shift - 69) / 12)) > 50 for note in CHORD
            )
        checks["release"] = not any(window(0, 1.85, 1.98))
        if channels == 4:
            checks["dry"] = tone(window(3, 0.3, 0.8), 440) > 4000
            checks["robot"] = min(tone(window(2, 0.3, 0.8), hz) for hz in (354, 526)) > 200
    elif test:
        for i in [0, 1] if test == "rack" else [0]:
            checks[f"audio{i + 1}"] = (
                max(window(i, 0.25, 0.5)) > 3800
                and max(map(abs, window(i, 0.75, 1.0))) < 2
                and max(window(i, 1.25, 1.5)) > 3800
            )
        if test == "reference":
            gated = window(1, 0.24, 0.54)
            hz = sum(x <= 0 < y for x, y in pairwise(gated)) * RATE / len(gated)
            checks["notePort"] = abs(hz - (port + 2) * 110) < 5
            checks["noteOff"] = not any(window(1, 0.9, 1.06))
            checks["velocityZero"] = max(window(1, 1.27, 1.46)) > 0 and not any(window(1, 1.7, 1.9))
    return checks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "build/engine")
    parser.add_argument("--seconds", type=int, choices=range(2, 61), default=3, metavar="2..60")
    parser.add_argument("--port", type=int, help="Demo MIDI port, defaults to last port")
    parser.add_argument("--events", type=Path, help="Timed JSON list of channel messages")
    parser.add_argument(
        "--test", choices=["reference", "rack", "keys"], help="Verify the included fixture"
    )
    parser.add_argument(
        "--expect", type=int, nargs="+", help="Require non-silent capture on these lanes"
    )
    parser.add_argument("--lane", type=int, default=1, help="First playback lane (1-based)")
    source = parser.add_mutually_exclusive_group()
    source.add_argument("--wav", type=Path, help="48 kHz PCM16 WAV. Default is a 440 Hz tone")
    source.add_argument("--silence", action="store_true", help="Drive a synth with MIDI alone")
    args = parser.parse_args()
    if args.test and (args.wav or args.silence or args.events or args.lane != 1):
        parser.error("--test requires the built-in stimulus")
    if args.events and args.port is not None:
        parser.error("Choose ports in the events file")
    with Console() as c:
        info = c.send("status")
        if info["streams"] or info.get("engine", [])[:2] != [0, 1]:
            parser.error("Requires an idle engine build with successful init")
        channels, ports = info["channels"], len(info["midi"])
        port = ports if args.port is None else args.port
        if args.expect and any(not 1 <= i <= channels for i in args.expect):
            parser.error("Expected capture channel outside the board profile")
        if args.test == "keys":
            if args.port is not None:
                parser.error("The Keys test uses every port")
            args.lane = 3 if channels == 4 else 1
            sequence = chord(ports)
        else:
            sequence = json.loads(args.events.read_text()) if args.events else demo(port)
        events = schedule(sequence, ports, args.seconds)
        audio = stimulus(args.wav, channels, args.lane, args.seconds, args.silence)
        args.out.mkdir(parents=True, exist_ok=True)
        try:
            c.send("quiet")
            c.send("depth 3")
            c.send("clear")
            time.sleep(0.01)
            c.send("engine 1")
            state, sent, data = run(c, audio, events, channels, args.seconds, args.out)
        finally:
            c.send("quiet")
        checks = check_return(data, channels, args.test, port)
        checks.update(
            duplex=state["streams"] == 3 and len(data) == (args.seconds + 1) * RATE * channels,
            events=state["engine"] == [1, 1, len(events), 0]
            and state["midi"] == [sum(p == i + 1 for _, p, _ in events) for i in range(ports)],
            timing=not any(state[k] for k in ("miss", "under", "over", "drops", "late", "bad")),
        )
        levels = []
        for i in range(channels):
            lane = data[i::channels]
            levels.append(
                {
                    "peak": max(map(abs, lane), default=0),
                    "rms": round(math.sqrt(sum(x * x for x in lane) / max(len(lane), 1)), 2),
                }
            )
        for i in args.expect or []:
            checks[f"signal{i}"] = levels[i - 1]["peak"] > 0
        avg = [cpu(state, i) for i in range(2)]
        result = {
            "board": c.board,
            "test": args.test,
            "stimulus": str(args.wav or ("silence" if args.silence else "440 Hz")),
            "lane": args.lane,
            "seconds": args.seconds,
            "midi": sent,
            "avg": avg,
            "peak": [state["core" + str(i)][2] / 10 for i in range(2)],
            "outputs": levels,
            "pico": state,
            "checks": checks,
            "passed": all(checks.values()),
        }
        (args.out / "result.json").write_text(json.dumps(result, indent=2) + "\n")
        print(
            f"Core 0 / 1 {avg} % busy · {state['maxBlockUs']} µs worst block · peaks {[v['peak'] for v in levels]}"
        )
        print(checks, args.out / "return.wav")
        return 0 if result["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
