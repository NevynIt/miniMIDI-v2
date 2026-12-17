"""Time complete CLI renders and verify the pitch and duration of the resulting audio."""
import math
import statistics
import struct
import subprocess
import tempfile
import time
import wave
from pathlib import Path

modes = ['FLOAT32', 'FIXED16', 'FIXED32', 'FLOAT64']
timings = {mode: [] for mode in modes}
with tempfile.TemporaryDirectory() as work:
    for trial in range(-1, 7):
        for i in range(len(modes)):
            mode = modes[(i + trial) % len(modes)]
            cli = f'build-{mode}/cli'
            output = Path(work, 'render.wav')
            output.unlink(missing_ok=True)
            start = time.perf_counter()
            subprocess.run([cli, 'render', 'examples/pluck.dsp', output], check=True)
            elapsed = time.perf_counter() - start
            if trial >= 0:
                timings[mode].append(elapsed * 1000)
            with wave.open(str(output)) as track:
                assert track.getnchannels() == 2 and track.getframerate() == 48000
                assert track.getnframes() == 96000
                samples = [x for x, _ in struct.iter_unpack('<hh', track.readframes(96000))]
            assert max(abs(x) for x in samples[-2400:]) <= 1

            def magnitude(hz):
                s = c = 0
                for n, x in enumerate(samples[:4800]):
                    a = 2 * math.pi * n * hz / 48000
                    s += x * math.sin(a)
                    c += x * math.cos(a)
                return math.hypot(s, c)

            assert magnitude(220) > magnitude(440) > 3 * magnitude(300)
for mode, ms in timings.items():
    print(f'{mode} ms/render {statistics.median(ms):.3f} [{min(ms):.3f}, {max(ms):.3f}]')
