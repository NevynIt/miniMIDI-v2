# Local verification

Intended URL https://ai.dweomyr.it/minimidi/contracts/D09/ . Local candidate only. Deployment is separate.

## Build from downloads

Use the layout in README.md, naming each dependency contract.hpp under its own final directory. From D09/final with GCC, make and the upstream Lua 5.4.8 source archive, run the following. Keep assertions enabled.

```sh
set -e
echo "4f18ddae154e793e46eeab727c59ef1c0c0c2b744e7b94219710d76f530629ae  lua-5.4.8.tar.gz" | sha256sum -c -
tar xf lua-5.4.8.tar.gz
src=lua-5.4.8/src
make -s -C "$src" MYCFLAGS=-fPIC liblua.a
g++ -std=c++17 -Wall -Wextra -Werror -O2 -I"$src" examples.cpp "$src/liblua.a" -lm -o check
timeout 5 ./check
```

[Lua archive](https://www.lua.org/ftp/lua-5.4.8.tar.gz). The player includes the Lua license and generated module. Download listen.cpp, verify.py and player.html for a rebuild. For repository replay run from D09/final. The following stages the exact headers and uses a separate Lua build for WASM.
Run from D09/final with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D09/final"
mkdir -p "$out"
pin=59c9ca19f1e3f182049b8348ccb2602bc49b82b3
git show "$pin:$root/D09/v2/contract.hpp" > "$out/contract.hpp"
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
make -s -C "$src" -j4 MYCFLAGS=-fPIC liblua.a
cp player.html verify.py listen.cpp offline.hpp support.hpp examples.cpp "$out/"
cd "$out"
g++ $flags -I"$src" examples.cpp "$src/liblua.a" -lm -o check
timeout 5 ./check
g++ $flags -I"$src" -shared -fPIC listen.cpp "$src/liblua.a" -lm -o listen.so
tar xf "$tmp/lua.tar.gz" -C "$out"
wasrc=lua-5.4.8/src
emmake make -s -C "$wasrc" -j4 CC=emcc AR="emar rcu" RANLIB=emranlib MYCFLAGS=-Oz liblua.a
em++ $flags -Oz -UNDEBUG -I"$wasrc" listen.cpp "$wasrc/liblua.a" --no-entry -sSINGLE_FILE -sMODULARIZE -sEXPORT_NAME=CueEngine -sENVIRONMENT=web -sEXPORTED_FUNCTIONS=_render,_selected,_countTurns -o cue.js
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1', 0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp', 'listen.cpp', 'player.html', 'verify.py', 'offline.hpp'):
            with urlopen(f'http://127.0.0.1:{server.server_port}/{name}') as response:
                assert response.read() == Path(name).read_bytes()
        print('7 exact downloads')
        import subprocess, sys
        subprocess.run([sys.executable, 'verify.py', f'http://127.0.0.1:{server.server_port}/player.html'], check=True)
    finally:
        server.shutdown()
        thread.join()
PY
```

Expected and observed on x86-64 Linux, GCC 12.2, exit 0. Archive checksum passed. GNU ar reported the redundant u modifier in Lua's makefile. All seven source downloads returned HTTP 200.

```
cue=3 turns=189 task=16 beat=2 mail=12
7 exact downloads
```

The turn count includes the request turn and is specific to the pinned Lua build. The test requires multiple resumptions and bounds the trusted fixture independently. Run only this known script. No sandbox or live permission is implied.

Expected and observed browser output was `offline ok: native PCM match, completed, interrupted, omitted, signal, mute, resume, stop`.

The test checks the fresh single-file Emscripten output (ignoring trailing whitespace) against the embedded script, loads the page over loopback HTTP at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, audio-clock labels, turn counts and every rendered buffer against native C++ using SHA-256. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop. Stop detaches the source and resets progress.


## Final integration

The second planner and runtime probes printed the expected `runs=1,2 task=16 entry=24` and `idle=1 resumes=1 peer=2` on GCC 12.2. The following uses the same pins as DECISIONS.md and redirects only the planner include.

```sh
set -e
t=$(mktemp -d)
base=labs/contract-design/contracts/D09/reviews
git show 17051e4b11e65bd2db3d16ad6a2308e54c9f1f65:$base/planner-2/client.cpp | sed 's|D09/v2/contract.hpp|contract.hpp|' > "$t/planner.cpp"
git show 04220b48bd9da8ccae1e296e1c666f89b6ba7844:$base/runtime-2/client.cpp > "$t/runtime.cpp"
for unit in planner runtime; do
  c++ -std=c++17 -I. -O2 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined "$t/$unit.cpp" -o "$t/test"
  "$t/test"
done
```

Open index.html over loopback and from disk. Check 320, 390 and 1280 CSS pixels, compare every source download, expand source panels and repeat the player checks inside the embedded frame with networking disabled. Expected and observed exact source bytes, no viewport overflow or autoplay, matching native PCM in all modes, audible signal before mute, silence on mute and Stop, signal after unmute and reset on Stop. Audio was measured digitally with physical output muted. No hardware qualification.
