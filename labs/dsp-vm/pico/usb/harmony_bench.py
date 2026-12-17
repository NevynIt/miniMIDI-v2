"""Measure the RAM-only Harmony demo on the assigned Linux USB bench."""
import argparse
import array
from collections import Counter
import json
import math
import os
from pathlib import Path
import select
import statistics
import subprocess
import sys
import time
import wave

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "build-harmony/host"))
from console import Console

RATE = 48000
SECONDS = 4
# Seconds, input bytes, expected signed return pitches. Every attack uses velocity 104.
SCORE = [
    (.25, [144, 60, 104], [62, 66, 69]),
    (.68, [176, 1, 127], [-66, 65]),
    (1.09, [144, 60, 0], [-62, -65, -69]),
    (1.30, [176, 1, 0], []),
    (1.46, [144, 60, 104], [62, 66, 69]),
    (1.80, [144, 67, 104], [73, 76]),
    (2.12, [128, 60, 0], [-62, -66]),
    (2.48, [128, 67, 0], [-69, -73, -76]),
    (2.82, [144, 60, 104, 144, 62, 104], [62, 66, 69, 64, 68, 71]),
    (3.17, [176, 1, 127], [-66, 65, -68, 67]),
    (3.51, [128, 60, 0, 128, 62, 0], [-62, -65, -69, -64, -67, -71]),
    (3.75, [176, 1, 0], []),
]


def check(value, error):
    if not value:
        raise RuntimeError(error)


def play(fd, data, notes, velocity=104):
    expected = []
    for key in notes:
        expected.extend([144, key, velocity] if key > 0 else [128, -key, 0])
    start = time.monotonic_ns()
    check(os.write(fd, bytes(data)) == len(data), "Partial RawMIDI write")
    reply = []
    while len(reply) < len(expected) and select.select([fd], [], [], .08)[0]:
        reply.extend(os.read(fd, 256))
    elapsed = (time.monotonic_ns() - start) / 1e6
    check(reply == expected, f"On {data} received {reply}, wanted {expected}")
    return dict(sent=data, received=reply, ms=elapsed if reply else None)


def inspect(path):
    raw = path.read_bytes()
    check(len(raw) == RATE * SECONDS * 4, "Short recording")
    pcm = array.array("h", raw)
    if sys.byteorder != "little":
        pcm.byteswap()
    left = pcm[::2]
    check(left == pcm[1::2], "Different left and right channels")
    peak = max(map(abs, left))
    check(0 < peak < 32767 and not any(left[-4800:]), "Silent, clipped or hanging audio")
    start = next(i for i, v in enumerate(left) if v)
    check(.15 < start / RATE < .35, "Unexpected first attack")

    def tone(at, key):
        first = start + round((at - SCORE[0][0]) * RATE)
        # A Hann window limits leakage between the six closely spaced pitches.
        segment = [v * (1 - math.cos(math.tau * i / 7200))
                   for i, v in enumerate(left[first:first + 7200])]
        w = math.tau * 440 * 2 ** ((key - 69) / 12) / RATE
        a = sum(v * math.cos(w * i) for i, v in enumerate(segment))
        b = sum(v * math.sin(w * i) for i, v in enumerate(segment))
        return round(2 * math.hypot(a, b) / len(segment))

    # Check sustained pitches after the old voices' release ramps have finished.
    spectra = {}
    for at, keys, absent in [(.42, [62, 66, 69], [60, 65]), (.85, [62, 65, 69], [66]),
                             (2.29, [69, 73, 76], [62, 66]), (2.97, [62, 64, 66, 68, 69, 71], []),
                             (3.34, [62, 64, 65, 67, 69, 71], [66, 68])]:
        levels = {k: tone(at, k) for k in keys + absent}
        check(all(levels[k] > 1000 for k in keys) and all(levels[k] < 700 for k in absent),
              f"Unexpected spectrum at {at}s: {levels}")
        spectra[at] = levels
    with wave.open(str(path.with_suffix(".wav")), "wb") as target:
        target.setparams((2, 2, RATE, 0, "NONE", "NONE"))
        target.writeframes(raw)
    path.unlink()
    return dict(peak=peak, first=start, amplitudes=spectra)


def capture(c, fd, path):
    with path.open("wb") as f, subprocess.Popen([
        "arecord", "-q", "-D", c.board["pcm"], "-t", "raw", "-f", "S16_LE",
        "-r", str(RATE), "-c", "2", "-d", str(SECONDS), "--period-size=48",
        "--buffer-size=1536"], stdout=f, stderr=subprocess.PIPE) as rec:
        start = time.monotonic()
        time.sleep(.15)
        check(c.send("status")["streams"] == 1, "USB capture did not start")
        c.send("clear")
        events = []
        for at, data, notes in SCORE:
            time.sleep(max(0, start + at - time.monotonic()))
            events.append(play(fd, data, notes))
        time.sleep(.12)
        state = c.send("status")
        _, errors = rec.communicate(timeout=2)
        check(not rec.returncode and not errors, f"ALSA capture error {errors}")
    check(not select.select([fd], [], [], 0)[0], "Unexpected MIDI after release")
    received = sum(len(e["sent"]) // 3 for e in events)
    check(state["engine"] == [1, 1, received, 0] and state["midi"] == [received]
          and state["packets"][1] > 3500, f"Incomplete run {state}")
    times = [e["ms"] for e in events if e["ms"] is not None]
    return dict(audio=inspect(path), events=events, counters=state, medianMs=statistics.median(times))


def bursts(c, fd, path):
    """Probe overload separately. Check every return even when a block runs late."""
    sets = [(60, 62), (24, 96), (60, 64, 67), (60, 62, 65), (60, 62, 65, 68),
            (48, 50, 53, 56, 60, 62), tuple(range(10, 101, 10))]
    results = []
    with subprocess.Popen(["arecord", "-q", "-D", c.board["pcm"], "-t", "raw", "-f",
                           "S16_LE", "-r", str(RATE), "-c", "2", "-d", "7"],
                          stdout=subprocess.DEVNULL, stderr=subprocess.PIPE) as rec:
        time.sleep(.2)
        for pitches in sets:
            for _ in range(5):
                uses = Counter()
                for attack in (True, False):
                    data, wanted = [], []
                    for key in pitches:
                        data.extend([144, key, 80] if attack else [128, key, 0])
                        for pitch in (key + 2, key + 6, key + 9):
                            uses[pitch] += 1 if attack else -1
                            if uses[pitch] == int(attack):
                                wanted.append(pitch if attack else -pitch)
                    c.send("clear")
                    time.sleep(.012)
                    event = play(fd, data, wanted, 80)
                    time.sleep(.03)
                    s = c.send("status")
                    check(s["streams"] == 1 and s["engine"] == [1, 1, len(pitches), 0],
                          f"Incomplete burst {s}")
                    results.append(dict(keys=pitches, attack=attack, outputs=len(wanted),
                                        event=event, counters=s))
        _, errors = rec.communicate(timeout=6)
        check(not rec.returncode and not errors, f"ALSA capture error {errors}")
    path.write_text(json.dumps(results, indent=2) + "\n")
    for pitches in sets:
        group = [r for r in results if r["keys"] == pitches and r["attack"]]
        print(pitches, "→", group[0]["outputs"], "notes. Peak block µs",
              [r["counters"]["maxBlockUs"] for r in group],
              "misses", sum(r["counters"]["miss"] for r in group))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--bursts", action="store_true", help="Also test deliberately excessive chords")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    check(args.runs > 0, "Need a positive run count")
    with Console() as c:
        check(c.board["port"] == "3-1" and c.board["serial"] == "E" * 16
              and c.board["product"] == "miniMIDI Harmony", "Expected the Harmony RAM bench")
        original = c.send("status")
        check(not original["streams"] and original["engine"][:2] == [1, 1]
              and not original["tones"], "Board is busy or unarmed")
        card = c.board["pcm"].split(":")[1].split(",")[0]
        fd = os.open(f"/dev/snd/midiC{card}D0", os.O_RDWR | os.O_NONBLOCK)
        runs = []
        try:
            for i in range(args.runs):
                result = capture(c, fd, args.out / f"take-{i+1}.raw")
                runs.append(result)
                (args.out / "results.json").write_text(json.dumps(
                    dict(initial=original, runs=runs), indent=2) + "\n")
                s = result["counters"]
                print(i+1, round(result["medianMs"], 3), "ms", {k: s[k] for k in
                      ("blocks", "maxProcessUs", "maxBlockUs", "miss", "under", "over",
                       "bad", "late", "drops")}, flush=True)
            if args.bursts:
                bursts(c, fd, args.out / "bursts.json")
        finally:
            os.close(fd)
    check(not any(r["counters"][k] for r in runs for k in
                  ("miss", "under", "over", "bad", "late", "drops")), "Deadline or USB errors")


if __name__ == "__main__":
    main()
