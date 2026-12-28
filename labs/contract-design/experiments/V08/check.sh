set -euo pipefail
cd "$(dirname "$0")"
python3 pins.py|cmp - handoff.json
R=548fea90b640be10541122ae0ebaa1854c3aaf4f:labs/usb-descriptors
mkdir -p build/r198/site
git show $R/r198/site/index.html >build/r198/site/index.html
for f in runtime retrigger;do git show $R/r200/$f.cjs >build/$f.cjs;done
flags=(-Ibuild -std=c++17 -Wall -Wextra -Werror -Ibuild/labs/contract-design/contracts -O2)
g++ "${flags[@]}" slice.cpp -o build/test
build/test >build/native
/opt/emsdk/upstream/emscripten/em++ "${flags[@]}" slice.cpp --no-entry -sEXPORTED_FUNCTIONS=_replay -sASSERTIONS=1 -sMODULARIZE -sEXPORT_NAME=Slice -sSINGLE_FILE -o build/player.js
(cd build; node retrigger.cjs >original.log)
sed -i "s/stats.cuts++;/globalThis.cutLog.push(until), stats.cuts++;/" build/r198/site/index.html
node verify.cjs
for i in build/labs/contract-design/contracts/*/final/contract.hpp;do
 printf '#include "%s"\n' "$i"|g++ -std=c++17 -Wall -Wextra -Werror -x c++ -fsyntax-only -
done
sha256sum build/native
python3 - <<'PY'
from pathlib import Path
Path('index.html').write_text(Path('page.html').read_text().replace('/*WASM*/',Path('build/player.js').read_text()))
PY
