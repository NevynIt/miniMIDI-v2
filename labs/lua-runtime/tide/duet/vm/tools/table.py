"""Generate Jill's 1024-entry midpoint sine lookup in the build tree."""
import math
import sys
from pathlib import Path

_, dest, fixed, width = sys.argv
samples = [math.sin((i + 0.5) * 2 * math.pi / 1024) for i in range(1024)]
if fixed == '1':
    samples = [int(x * (1 << (int(width) - 1))) for x in samples]
Path(dest).write_text(',\n'.join(f'Sample({x})' for x in samples) + '\n')
