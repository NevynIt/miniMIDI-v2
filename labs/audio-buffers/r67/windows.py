"""Generate contiguous, unmodified R37 words around the failed handover."""

from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/r67"
sys.path.insert(0, str(OUT / "up"))
import inputs

if __name__ == "__main__":
    data = inputs.r.reference()
    with (OUT / "window.inc").open("w") as f:
        for i in range(32766, 32778):
            print(
                "{"
                + ",".join(map(str, struct.unpack_from("<16H", data, i * 32)))
                + "},",
                file=f,
            )
