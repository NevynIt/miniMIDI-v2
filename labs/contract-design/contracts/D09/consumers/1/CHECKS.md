# Local replay

Run from the consumer directory with assertions enabled.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D09/final"
mkdir -p "$out"
pin=6b5562dc668f1c1e05f168b892adfef2ac729f5a
git show "$pin:$root/D09/v1/contract.hpp" > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
stage_header D03R cdcf44caa919773c02e4480f445d1b9b5e8014ed
stage_header D04R 921ae0ce9ee519f2e130042d43241aa90c8d2fc8
stage_header D06 bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
stage_header D08 a951ba5977f2c82794195c4a0312a0996f6f3ad8
git show "$pin:labs/lua-runtime/vendor/lua-5.4.8.tar.gz" > "$tmp/lua.tar.gz"
echo "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  $tmp/lua.tar.gz" | sha256sum -c -
tar xf "$tmp/lua.tar.gz" -C "$tmp"
src="$tmp/lua-5.4.8/src"
make -s -C "$src" -j4 liblua.a
cp support.hpp examples.cpp "$out/"
cd "$out"
g++ $flags -I"$src" examples.cpp "$src/liblua.a" -lm -o check
timeout 5 ./check
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1', 0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp'):
            with urlopen(f'http://127.0.0.1:{server.server_port}/{name}') as response:
                assert response.read() == Path(name).read_bytes()
        print('3 exact downloads')
    finally:
        server.shutdown()
        thread.join()
PY
```

Expected and observed on x86-64 Linux, GCC 12.2, exit 0. Archive checksum passed. GNU ar reported the redundant u modifier in Lua's makefile. All three source downloads returned HTTP 200.

```
cue=3 turns=189 task=16 beat=2 mail=12
3 exact downloads
```

The turn count includes the request turn and is specific to the pinned Lua build. The test requires multiple resumptions and bounds the trusted fixture independently. Run only this known script. No sandbox or live permission is implied. Local publication checks cover staged sources for pass one.
