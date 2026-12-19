"""Local periodogram on the middle 100 ms. Print numerical levels only."""

import math
import numpy as np


def measure(samples, hz=1000):
    if hz not in (1000, 1200):
        raise ValueError("Unexpected frequency")
    x = np.asarray(samples, dtype=np.float64)
    if x.shape != (7680,) or not np.isfinite(x).all():
        raise ValueError("Expected 160 ms at 48 kHz")
    y = x[1440:-1440]
    w = np.hanning(len(y))
    amp = 2 * np.abs(np.fft.rfft((y - y.mean()) * w)) / w.sum()
    bins = np.arange(1, 6) * (hz // 10)
    harmonics = amp[bins]
    noise = np.array(
        [np.median(np.r_[amp[k - 15 : k - 3], amp[k + 4 : k + 16]]) for k in bins]
    )

    def db(a):
        return 20 * np.log10(np.maximum(a, 1e-10) / 8388608)

    dbh = db(harmonics)
    # Adjacent frequency bins estimate contamination by ambient and mic noise.
    snr = dbh - db(noise)
    h2_5 = 20 * math.log10(
        max(np.linalg.norm(harmonics[1:]), 1e-10) / max(harmonics[0], 1e-10)
    )
    return dict(
        peak=float(db(np.max(np.abs(x)))),
        rms=float(db(np.sqrt(np.mean(x * x)))),
        h=dbh,
        above=snr,
        apparent=h2_5,
        fixed=db(amp[[200, 400]]),
        clipped=int((np.abs(x) >= 8388352).sum()),
    )


def report(b, log):
    x = np.frombuffer(b, dtype="<i4").astype(np.int64)
    peak, energy = map(int, log["signal"].split(","))
    if max(abs(x)) != peak or int(x @ x) != energy:
        raise ValueError("Wave differs from on-board meter")
    m = measure(x, int(log.get("hz", 1000)))
    print("fundamental and H2-H5 peak dBFS", *m["h"].round(2))
    print(
        "dB above adjacent bins",
        *m["above"].round(2),
        "apparent H2-H5 dBc",
        round(m["apparent"], 2)
    )
    print("fixed 2 and 4 kHz dBFS", *m["fixed"].round(2))
    if m["above"][0] < 15:
        print("INCONCLUSIVE weak fundamental")
    elif m["apparent"] > -30 and max(m["above"][1:]) >= 12:
        print("WARNING strong harmonic")
    if m["clipped"] or m["peak"] >= -18:
        print("WARNING input overload")
