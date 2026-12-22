#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash r101/build.sh prepare
out=build/r105
mkdir -p "$out"
flags=(-std=c++20 -O3 -Ibuild/r101 -I../patchbay/include -I../sequencer/include -DAPC_LIVE_SAMPLES=1 -DAPC_R105=1 -DPATCHBAY_FIXED16=1 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
stock=(../patchbay/src/engine.cpp ../sequencer/src/{editor,player,transport,record}.cpp)
g++ "${flags[@]}" r101/test.cpp "${stock[@]}" -o "$out/check"
"$out/check" > "$out/replay.txt"
cmp "$out/replay.txt" r101/results/test.txt
cat "$out/replay.txt"
g++ "${flags[@]}" r105/test.cpp "${stock[@]}" -o "$out/answer"
"$out/answer" | tee "$out/answer.txt"
python3 - <<'PYTHON'
import json
from pathlib import Path
take = json.loads(Path("r105/results.json").read_text())["show"]
expected = f"Halo stereo={take['stereo_crc32']} first198000={take['first_198000_frames_crc32']} bars "
assert Path("build/r105/answer.txt").read_text().splitlines()[0] == expected + " ".join(take["bar_crc32"])
print("Matches measured Alpha USB stereo CRC32 in all eight bars")
PYTHON
