"""Offline checks for four paths in the R01 session. Emit aggregate numbers only."""

import argparse
from pathlib import Path
import wave

import numpy as np


def strength(phasors):
    """Mean unit-vector length across trials, without louder-trial weighting."""
    a = np.abs(phasors)
    return np.abs(np.mean(phasors / np.maximum(a, 1e-20), axis=0))


def spectrum(samples, size=None):
    window = np.hanning(samples.shape[-1])
    return np.fft.rfft(
        (samples - samples.mean(axis=-1, keepdims=True)) * window, n=size
    ) * (2 / window.sum())


def compare(drives, samples):
    # Same 100 ms as analyze.py, 10 Hz bins.
    z = spectrum(samples[:, 1440:-1440])
    level = 20 * np.log10(np.maximum(np.abs(z[:, 100]), 1e-20))
    r = strength(z)
    return dict(
        phase=np.angle(z[:, 100], deg=True),
        spread=np.std(level - drives),
        slope=np.polyfit(drives, level, 1)[0],
        r=r[100],
        control=np.max(r[np.r_[85:97, 104:116]]),
    )


def warning(samples, harmonic):
    # Interpolate for the strongest line near the flagged bin. Zero padding
    # changes the frequency grid, not the physical resolving power.
    n = 1000 * harmonic
    amp = np.abs(spectrum(samples, 48000))
    strongest = n - 40 + np.argmax(amp[n - 40 : n + 41])
    # Six separate 20 ms windows inside the flat part of the envelope.
    z = spectrum(samples.reshape(8, 960)[1:-1])
    phase = np.unwrap(np.angle(z[:, [20, 20 * harmonic]]), axis=0)
    span = np.ptp(np.rad2deg(phase), axis=0)
    change = 20 * np.log10(abs(z[-1, 20 * harmonic] / z[0, 20 * harmonic]))
    return strongest, span, change


def read(path):
    with wave.open(str(path), "rb") as f:
        if f.getparams()[:4] != (1, 4, 48000, 7680):
            raise ValueError("Unexpected local response format")
        return np.frombuffer(f.readframes(7680), "<i4") / 2**31


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("private", type=Path)
    folder = parser.parse_args().private
    print("R01 UTC 2026-12-19. First A72 masked, using its repeat.")
    for src, stop, harmonic in (("A", 56, 2), ("C", 52, 4)):
        drives = np.arange(-72, -stop, 4)
        print(src, "pre-warning drive peaks in dBFS", *drives)
        for mic in "AB":
            files = sorted(folder.glob(f"*-{src}??-{mic}.wav"))
            if src == "A":
                if not files[0].name.startswith("121355-A72"):
                    raise ValueError("Missing initial masked trial")
                files = files[1:]
            if [p.stem[7:] for p in files] != [
                f"{src}{db}-{mic}" for db in range(72, stop - 1, -4)
            ]:
                raise ValueError("Unexpected trial sequence")
            m = compare(drives, np.stack([read(p) for p in files[:-1]]))
            print(src, "to", mic, "1 kHz phases in degrees", *np.round(m["phase"], 1))
            print(
                f"  concentration {m['r']:.5f} adjacent max {m['control']:.5f}"
                f" response slope {m['slope']:.3f} gain SD {m['spread']:.2f} dB"
            )
            freq, span, change = warning(read(files[-1]), harmonic)
            print(
                f"  warning at -{stop} dBFS. Near H{harmonic} peak {freq} Hz."
                f" Phase spans H1 {span[0]:.1f} H{harmonic} {span[1]:.1f} deg."
                f" Plateau H{harmonic} change {change:+.1f} dB"
            )


if __name__ == "__main__":
    main()
