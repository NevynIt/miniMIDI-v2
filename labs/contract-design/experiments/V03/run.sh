set -eu
cd "$(dirname "$0")"
stop(){ test ! -e /workspace/miniMIDI-v2/labs/orchestration/rounds/CONTRACT-DESIGN-STOP; }
stop
python3 inputs.py
flags=(-Iout -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
echo '#include "D03R/final/contract.hpp"'|g++ "${flags[@]}" -x c++ -fsyntax-only -
g++ "${flags[@]}" -O2 -fsanitize=undefined -fno-sanitize-recover=all replay.cpp -o out/check
out/check >out/result
diff golden.csv out/result
stop
source /opt/emsdk/emsdk_env.sh >/dev/null 2>&1
em++ "${flags[@]}" -Oz replay.cpp --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render -o out/play.wasm
node verify.cjs
stop
python3 - <<'PY'
import base64,csv,json
from pathlib import Path
events=[list(map(int,r)) for r in list(csv.reader(open('out/result')))[1:]]
Path('out/index.html').write_text(Path('page.in').read_text().replace('MODULE',base64.b64encode(Path('out/play.wasm').read_bytes()).decode()).replace('EVENTS',json.dumps(events)))
PY
cmp out/index.html index.html
sha256sum out/native
