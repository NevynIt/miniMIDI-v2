"""Build the separate, dated acoustic fixture offline. Never opens a device."""

import hashlib
import math
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/lag"
HUB = "944f99fd6199415ec589120b974a3ad0fdb3f7d7"
FS = 48000
N = 7680


def waveform(n):
    t = n / FS
    u = min(1.0, n / 960, (N - 1 - n) / 960)
    return 2 * math.pi * (750 * t + 7500 * t * t), u * u * (3 - 2 * u)


def table():
    for i in range(N):
        phase, envelope = waveform(i)
        yield round(32767 * envelope * math.sin(phase))


def export(name):
    return subprocess.check_output(
        ["git", "show", f"{HUB}:labs/probe-hub/{name}"], cwd=ROOT, text=True
    )


def main():
    src = OUT / "source"
    app = src / "experiments/r01"
    build = OUT / "pico"
    app.mkdir(parents=True, exist_ok=True)
    (src / "src").mkdir(exist_ok=True)
    origin = "experiments/r01/"
    # Keep the qualified pin assignment, clocks, input limits, mute, watchdog,
    # paired control, timeouts, frame counters and CRC transfer unchanged.
    code = export(origin + "trial.cpp")
    code = code.replace("R30 idle", "R02 lag idle").replace("hz=1000", "hz=750")
    parser = "(s[4] == 'A' || s[4] == 'C') && (s[7] == 'N' || s[7] == 'S')"
    if code.count(parser) != 1:
        raise ValueError("unexpected command parser")
    code = code.replace(parser, "s[4] == 'A' && s[7] == 'N'")
    wave = export(origin + "wave.hpp").split("// One 1 kHz")[0]
    wave = wave.replace("db >= 40", "db >= 60")
    samples = list(table())
    wave += "constexpr int16_t chirp[] = {\n"
    for i in range(0, N, 16):
        wave += ",".join(map(str, samples[i : i + 16])) + ",\n"
    wave += """};
constexpr int32_t sample(unsigned n, unsigned db, bool = false) {
  return n < frames && valid(db) ? int32_t(chirp[n]) * peak(db) / 32767 : 0;
}
static_assert(sizeof chirp == 2 * frames && frames == 7680);
static_assert(!valid(56) && peak(60) == 8389 && peak(72) == 2107);
} // namespace r01
"""
    digest = hashlib.sha256()
    for path, data in (
        (app / "trial.cpp", code),
        (app / "wave.hpp", wave),
        (app / "duplex.pio", export(origin + "duplex.pio")),
        (app / "CMakeLists.txt", export(origin + "CMakeLists.txt")),
        (src / "experiments/transport.pio", export("experiments/transport.pio")),
        (src / "src/yd_bench.hpp", export("src/yd_bench.hpp")),
    ):
        path.write_text(data)
        digest.update(data.encode())
    version = digest.hexdigest()[:12]
    host = export(origin + "capture.py").split("def main(")[0]
    host = host.replace("else 1000)", "else 750)").replace(
        "rig.devices()", "rig.device()"
    )
    (OUT / "acquire.py").write_text(host)
    subprocess.run(
        [
            "cmake",
            "-G",
            "Ninja",
            "-S",
            app,
            "-B",
            build,
            "-DCMAKE_BUILD_TYPE=Release",
            "-DPICO_BOARD=pico",
            f"-DR01_SOURCE={version}",
        ],
        check=True,
    )
    subprocess.run(["cmake", "--build", build, "-j6"], check=True)
    (build / "source.txt").write_text(version + "\n")
    print("R02 lag", version)


if __name__ == "__main__":
    main()
