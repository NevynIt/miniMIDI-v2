"""Offline replay of a take. Compare speaker drive to each mic, without playback."""

import argparse
import base64
import json
from pathlib import Path
import subprocess
import tempfile
import numpy as np
from export import decode


def replay(folder, travel):
    lines = [
        json.loads(line)
        for line in (folder / "timeline.jsonl").read_text().splitlines()
    ]
    inputs = {
        r["k"]: [e[1:] for e in r["received"]] for r in lines if r.get("received")
    }
    count = (folder / "mix.raw").stat().st_size // 1536
    commands = "".join(json.dumps(inputs.get(i, [])) + "\n" for i in range(count))
    with tempfile.TemporaryDirectory() as tmp:
        target = Path(tmp) / "direct"
        node = Path(__file__).with_name("mix.cjs")
        data = subprocess.check_output(
            ["node", node, target], text=True, input=commands
        )
        assert target.read_bytes() == (folder / "mix.raw").read_bytes()
    chunks = [json.loads(line) for line in data.splitlines()[1:]]
    assert len(chunks) == count
    length = len((folder / "mic1.raw").read_bytes()) * 6
    amp = np.zeros(length // 384)
    gate = np.zeros(length)
    fade = np.minimum(480, np.minimum(np.arange(7680), np.arange(7679, -1, -1)))
    gain = 0
    last = -100000
    pcm = np.zeros(length // 6)
    high = np.zeros_like(amp)
    for k, r in enumerate(chunks[: len(amp) - 5]):
        t = (k + 5) * 384
        main = min(126, r["master"])
        target = max(0, (main - 88) * travel // 38)
        gain = min(target, gain + int(k % 16 == 0))
        high[k + 5] = gain * 0.5
        amp[k + 5] = round(64 * 10 ** (gain / 40))
        if r["attack"] and t > 9600 and t + 7680 + 6000 < length and t - last >= 8448:
            last = t
            gate[t : t + 7680] = fade
        pcm[t // 6 : t // 6 + 64] = (
            np.frombuffer(base64.b64decode(r["pcm"]), dtype=np.uint8).astype(float)
            - 127
        )
    pos = np.arange(1, 7)
    linear = ((np.roll(pcm, 1)[:, None] * (6 - pos) + pcm[:, None] * pos) / 6).ravel()
    output = np.trunc(np.trunc(linear * np.repeat(amp, 384)) * gate / 480)
    print("Nonzero frames", np.count_nonzero(output), "max gain", high.max())
    return output.reshape(-1, 6).mean(axis=1), high


def db(x):
    return 20 * np.log10(np.maximum(1e-10, x))


def rms(samples):
    return np.sqrt(np.mean(samples * samples))


def transfer(x, y, lo, hi, n=256):
    # Fit a single linear impulse response to many different short excerpts.
    # Solve the regularized normal equations using lagged cross-products.
    start, end = round(lo * 8000), round(hi * 8000)

    def corr(a, b):
        return np.fft.irfft(
            np.conj(np.fft.rfft(a, 2 * len(a))) * np.fft.rfft(b, 2 * len(a))
        )[:n]

    xx = corr(x[start:end], x[start:end])
    xy = corr(x[start:end], y[start:end])
    cov = xx[np.abs(np.subtract.outer(np.arange(n), np.arange(n)))]
    return np.linalg.solve(cov + np.eye(n) * 0.002 * xx[0], xy)


def align(samples, drift, origin):
    # Positive drift means additional recorder samples per second.
    if not drift:
        return samples
    t = np.arange(len(samples))
    pos = t + drift * (t / 8000 - origin)
    nearest = np.rint(pos).astype(int)
    out = np.zeros(len(samples))
    for k in range(-10, 11):
        u = pos - nearest - k
        out += (
            np.sinc(u) * np.sinc(u / 11) * samples[np.clip(nearest + k, 0, len(t) - 1)]
        )
    return out


def compare(folder, travel, fit, step, drift):
    x, gain = replay(folder, travel)
    y = [decode((folder / f"mic{i}.raw").read_bytes()).astype(float) for i in [1, 2]]
    y = [np.diff(s, prepend=0) for s in y]
    y[1] = align(y[1], drift, 34.5)
    pred = [np.convolve(x, transfer(x, s, *fit))[: len(x)] for s in y]
    print(
        "Time · monitor dB · drive RMS / peak dBFS · each mic ΔRMS dBFS / relative gain dB / unexplained %"
    )
    for start in range(0, len(x), int(step * 8000)):
        sl = slice(start, start + int(step * 8000))
        z = x[sl]
        if rms(z) < 1:
            continue
        result = []
        for s, p in zip(y, pred):
            uu, vv = p[sl], s[sl]
            scale = np.sum(uu * vv) / max(1, np.sum(uu * uu))
            res = rms(vv - scale * uu) / max(0.001, rms(vv))
            result.extend([db(rms(vv) / 8388608), db(scale), 100 * res])
        print(
            " ".join(
                f"{v:6.1f}"
                for v in [
                    start / 8000,
                    gain[start // 64],
                    db(rms(z) / 8388608),
                    db(abs(z).max() / 8388608),
                    *result,
                ]
            )
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("travel", type=int, choices=[0, 40, 64, 104])
    p.add_argument("--fit", type=float, nargs=2, default=(29, 42))
    p.add_argument("--step", type=float, default=0.5)
    p.add_argument(
        "--drift", type=float, default=0, help="B recorder drift in samples per second"
    )
    opts = p.parse_args()
    compare(opts.folder, opts.travel, opts.fit, opts.step, opts.drift)
