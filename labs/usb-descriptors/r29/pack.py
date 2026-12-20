"""Pack the fixed R08 project, with its score, cue and program checks intact."""

from pathlib import Path
import sys
import struct

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "studio/setup"))
import prepare

folder = Path(sys.argv[1])
prepare.generate(folder)
data = bytes.fromhex(prepare.project()[0]["bytes"])
size = struct.unpack_from("<4I", data, 24)
start = 456 + sum(size[:3])
score = data[start + size[3] + struct.unpack_from("<I", data, 20)[0] :]
assert score == prepare.afterglow()[0]
for name, block in (("after", score), ("velvet", data[start : start + size[3]])):
    (folder / (name + ".inc")).write_text(",".join(str(b) for b in block) + "\n")
