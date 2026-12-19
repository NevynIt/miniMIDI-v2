"""Export an anonymized 2 KiB page read time series for the host cache model."""

from pathlib import Path
import sys

for line in Path(sys.argv[1]).read_text().splitlines():
    if line.startswith("latency "):
        _, mode, keys, total, *values = line.split()
        if mode == sys.argv[2] and keys == sys.argv[3]:
            assert len(values) == int(total) > 0 and all(0 < int(x) <= 65535 for x in values)
            print(*values, sep="\n")
            break
else:
    raise ValueError("No matching page measurements")
