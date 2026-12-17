"""Generate one periodic Q15 sine with the delta to its next sample in the high half."""
import math
import sys
from pathlib import Path

wave = [round(0.9 * 32768 * math.sin(2 * math.pi * i / 256)) for i in range(256)]
records = []
for i, v in enumerate(wave):
    d = wave[(i + 1) % 256] - v
    assert -32768 <= d < 32768
    records.append(f"0x{((d & 65535) << 16 | (v & 65535)):08x}u")
Path(sys.argv[1]).write_text(",\n".join(records) + "\n")
