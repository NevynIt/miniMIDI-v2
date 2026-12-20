"""Cross-check every software path against the direct R22 score. No USB."""

import hashlib
import itertools
import subprocess
import sys
from pathlib import Path

build = Path(__file__).resolve().parents[1] / "build-r16"
if __name__ == "__main__":
    executable = sys.argv[1] if len(sys.argv) > 1 else "host"
    counts = [1, 2, 3, 6, 18, 30, 39, 48] if executable != "host" else range(1, 49)
    n = 0
    for v in counts:
        ref = subprocess.check_output([build / "reference", str(v)])
        assert len(ref) == 211200 and not any(ref[:38400])
        if v == 18:
            assert (
                hashlib.sha256(ref[38400:]).hexdigest()
                == "b7272c9eb26fa610003e76764d4d21962eae34f79a79a74b49f4e47e514bb604"
            )
        for e in range(5):
            for text, data in itertools.product(range(2 if e < 2 else 1), repeat=2):
                result = subprocess.check_output(
                    [build / executable, str(v), str(e), str(text), str(data)]
                )
                if result != ref:
                    raise RuntimeError(
                        f"Signal mismatch at {v} voices, {e}/{text}/{data}"
                    )
                n += 1
    print(executable, n, "full renders matched", n * 105600, "samples")
