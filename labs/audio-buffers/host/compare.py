"""Decode the R02 capture and measure it against the transport-free render."""

import argparse
from array import array
import csv
import json
from pathlib import Path
import subprocess
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
RATE, BLOCK, SLOTS = 48000, 32, 7500
N = BLOCK * SLOTS
CHANNELS = ("dry", "bypass", "echo", "marker")


def split(raw):
    a = array("h", raw)
    if sys.byteorder != "little":
        a.byteswap()
    return [a[i::4] for i in range(4)]


def write_wav(path, samples):
    if sys.byteorder != "little":
        samples = array("h", samples)
        samples.byteswap()
    with wave.open(str(path), "wb") as w:
        w.setparams((1, 2, RATE, 0, "NONE", "PCM"))
        w.writeframes(samples.tobytes())


def measure(raw, reference, lead, dest):
    """Match the first slot header once. Never stretch, resync or trim a gap away."""
    if len(raw) % 8 or len(reference) != N * 8:
        raise ValueError("incomplete four-channel frame or invalid reference length")
    expected = split(reference)
    samples = split(raw)
    mark = samples[3]
    start = mark.index(-2048)
    if mark[start : start + 32] != expected[3][:32] or len(mark) < start + N:
        raise ValueError("missing first slot or incomplete take")
    got = [ch[start : start + N] for ch in samples]
    dry, bypass, wet, tag = got
    report = {
        "sample_rate": RATE,
        "lead": lead,
        "frames": N,
        "usb_prefix_frames": start,
    }
    errors = {}
    for name, actual, wanted in zip(CHANNELS, got, expected):
        different = sum(a != b for a, b in zip(actual, wanted))
        errors[name] = different
        if different:
            report[name + "_first_difference"] = next(
                i for i in range(N) if actual[i] != wanted[i]
            )
        if name != "marker":
            write_wav(dest / (name + ".wav"), actual)
    report["different_frames"] = errors

    # Slot identifiers and event receipts are carried by the fourth channel.
    def first_nonzero(x):
        return next((i for i, v in enumerate(x) if v), None)

    first = next(t for t in expected[3][2::BLOCK] if t) - 1
    for name, s in (("dry", dry), ("bypass", bypass), ("echo", wet)):
        i = first_nonzero(s)
        report["note_to_" + name + "_frames"] = None if i is None else i - first * BLOCK
    diff = first_nonzero(a - b for a, b in zip(wet, bypass))
    first_return = first_nonzero(bypass)
    report["repeat_frames"] = (
        None if diff is None or first_return is None else diff - first_return
    )
    with (dest / "trace.csv").open("w", newline="") as f:
        writer = csv.writer(f)
        writer.writerow(
            "wire_slot,frame,b_source,c_source,b_on,b_off,c_on,c_off,b_held,c_held,dry_peak,bypass_peak,echo_peak,marker_ok".split(
                ","
            )
        )
        releases = [{}, {}]
        due = {}
        for k in range(SLOTS):
            i = k * BLOCK
            b, c, bc, cc, bh, ch = tag[i + 2 : i + 8]
            for j, (stamp, count) in enumerate(((b, bc), (c, cc))):
                off = count & 15
                if stamp and off:
                    releases[j].setdefault(stamp - 1, []).extend([k] * off)
            expected_off = expected[3][i + 4] & 15
            if expected_off:
                due[expected[3][i + 2] - 1] = expected_off
            peaks = [max(map(abs, s[i : i + BLOCK])) for s in got[:3]]
            writer.writerow(
                [
                    k,
                    i,
                    b - 1,
                    c - 1,
                    bc >> 4,
                    bc & 15,
                    cc >> 4,
                    cc & 15,
                    bh,
                    ch,
                    *peaks,
                    int(tag[i : i + BLOCK] == expected[3][i : i + BLOCK]),
                ]
            )
    for j, name in enumerate(("b", "c")):
        offset = (j + 1) * (lead + 1)
        report[name + "_missing_releases"] = sum(
            max(0, count - len(releases[j].get(k, []))) for k, count in due.items()
        )
        report[name + "_late_releases"] = sum(
            slot > k + offset for k, v in releases[j].items() for slot in v
        )
    report["match"] = not any(errors.values())
    return report


def run(dest, lead, capture=None):
    dest.mkdir(exist_ok=True, parents=True)
    renderer = ROOT / "build" / "render"
    ref = subprocess.check_output([renderer, str(lead)])
    (dest / "score.csv").write_bytes(subprocess.check_output([renderer, "--score"]))
    stats = measure(capture.read_bytes() if capture else ref, ref, lead, dest)
    stats["source"] = "external capture" if capture else "C++ model"
    (dest / "metrics.json").write_text(json.dumps(stats, indent=2) + "\n")
    print(json.dumps(stats))
    return stats


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--lead", type=int, choices=(1, 2, 3), default=2)
    p.add_argument("--capture", type=Path, help="interleaved S16_LE x4 at 48000 Hz")
    p.add_argument("--out", type=Path, required=True)
    args = p.parse_args()
    sys.exit(0 if run(args.out, args.lead, args.capture)["match"] else 1)
