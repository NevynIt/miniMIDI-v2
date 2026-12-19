"""One attended local check with the pinned Probe Hub fixture, or offline self-test."""

from datetime import datetime, timezone
import json
import math
import os
from pathlib import Path
import signal
import sys

import numpy as np

from build_lag import FS, N, OUT, waveform


def db(x):
    return round(20 * math.log10(max(float(x), 1e-12)), 2)


def measure(pcm):
    # Complex matched filter. The magnitude is independent of speaker polarity.
    # Zero-padding avoids any circular overlap of the two ends of the clip.
    phase, amp = np.array([waveform(n) for n in range(N)]).T
    x = pcm.astype(float) - pcm.mean()
    fft = np.fft.fft(x, 2 * N)
    energy = np.linalg.norm(x) * np.linalg.norm(amp)
    if not energy:
        raise ValueError("silent input")
    peaks = []
    for order in (1, 2, 3):
        ref = amp * np.exp(1j * order * phase)
        corr = np.abs(np.fft.ifft(fft * np.fft.fft(ref, 2 * N).conj()))
        peaks.append(corr[:481].max())
        if order == 1:
            lag = int(np.argmax(corr[:481]))
            half = corr[lag] / math.sqrt(2)
            lo = hi = lag
            while lo > 0 and corr[lo - 1] >= half:
                lo -= 1
            while hi < 480 and corr[hi + 1] >= half:
                hi += 1
            other = np.abs(np.arange(481) - lag) >= 24
            metrics = {
                "peak_frame": lag,
                "lag_ms": round(1000 * lag / FS, 4),
                "minus3dB_frames": [lo, hi],
                "correlation": round(float(corr[lag] * math.sqrt(2) / energy), 4),
                "peak_over_far_median_db": db(corr[lag] / np.median(corr[1440:3360])),
                "peak_over_competitor_db": db(corr[lag] / max(corr[:481][other])),
            }
    metrics["matched_h2_dbc"] = db(peaks[1] / peaks[0])
    metrics["matched_h3_dbc"] = db(peaks[2] / peaks[0])
    return metrics


def test():
    phase, amp = np.array([waveform(n) for n in range(N)]).T
    for lag in (0, 37, 161, 480):
        ref = -amp * (np.sin(phase) + 0.1 * np.sin(2 * phase))
        pcm = np.pad(ref, (lag, 0))[:N] + 0.01 * np.random.default_rng(lag).normal(
            size=N
        )
        m = measure(pcm)
        assert m["peak_frame"] == lag and abs(m["matched_h2_dbc"] + 20) < 0.3, m
    print(
        "Matched filter recovered synthetic delay, inverted polarity and second harmonic"
    )


def step(mode):
    import rig

    sys.path.insert(1, str(OUT))
    import acquire

    signal.signal(signal.SIGINT, acquire.stop)
    signal.signal(signal.SIGTERM, acquire.stop)
    acquire.open_window()
    options = {"meterB": ("M", 0, [2]), "meterA": ("M", 0, [1])}
    for cmd in ("zero", "cut", "timeout"):
        options[cmd] = ("Z", 0, [1, 2, 3])
    for gain in (72, 68, 64, 60):
        options[f"A{gain}N"] = ("A", gain, [1, 2, 3])
    src, gain, peers = options[mode]
    os.umask(0o077)
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    folder = rig.ROOT / ".private/lag" / f"{stamp}-{mode}"
    folder.mkdir(parents=True)
    record = {
        "utc": stamp,
        "mode": mode,
        "speaker": src if gain else None,
        "drive_peak_dbfs": -gain if gain else None,
        "peers": {},
    }
    logs, clips = acquire.perform(mode, src, gain, peers)
    for i, log in logs.items():
        stats = {
            k: int(log[k])
            for k in ("elapsed", "gap", "queued", "lost", "clip", "right", "changes")
        }
        record["peers"][rig.BOARDS[i][0]] = stats
        if i == 3:
            continue
        for key, n in (("floor", 2880), ("signal", N), ("post", 2400)):
            peak, energy = map(int, log[key].split(","))
            stats[key + "_peak_dbfs"] = db(peak / 8388608)
            stats[key + "_rms_dbfs"] = db(math.sqrt(energy / n) / 8388608)
        if gain:
            pcm = np.frombuffer(clips[i], "<i4").astype(np.int64)
            rig.check(
                (np.max(np.abs(pcm)), pcm @ pcm)
                == tuple(map(int, log["signal"].split(","))),
                "Mic transfer mismatch",
            )
            (folder / f"mic{i}.s32le").write_bytes(clips[i])
            stats.update(measure(pcm))
        else:
            stats["steady_ac_rms_dbfs"] = round(
                float(np.median([w[2] for w in acquire.windows(log)[9:]])), 2
            )
    record["passed"] = True
    (folder / "result.json").write_text(json.dumps(record, indent=2) + "\n")
    print(json.dumps(record))


if __name__ == "__main__":
    (mode,) = sys.argv[1:]
    if mode == "test":
        test()
    else:
        step(mode)
