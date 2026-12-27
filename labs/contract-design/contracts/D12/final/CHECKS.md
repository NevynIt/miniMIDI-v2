# D12 local verification

Intended publication https://ai.dweomyr.it/minimidi/contracts/D12/ pending host sync.

For downloads, save contract.hpp, support.hpp, examples.cpp, listen.cpp, player.html and verify.py together under D12/final. Save D01.hpp as D01/final/contract.hpp under the same parent as D12. Use a disposable copy and skip the Git preparation below. Start at Compile and run with the tools listed here.

## Git preparation

Run from D12/final with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D12/final"
mkdir -p "$out" "$tmp/D01/final"
git show 70b75eeac448d32d28d97efc2cfab1c1996a0823:$root/D12/v2/contract.hpp > "$out/contract.hpp"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
cp player.html listen.cpp verify.py examples.cpp support.hpp "$out/"
cd "$out"
```

## Compile and run

```sh
set -eu
out=$PWD
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
g++ $flags examples.cpp -o check
./check
g++ $flags -fsanitize=undefined -fno-sanitize-recover=all examples.cpp -o sanitized
./sanitized
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_misses listen.cpp -o loop.wasm
g++ $flags -fPIC -shared listen.cpp -o listen.so
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1', 0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp', 'listen.cpp', 'player.html', 'verify.py'):
            with urlopen(f'http://127.0.0.1:{server.server_port}/{name}') as response:
                assert response.read() == Path(name).read_bytes()
        print('6 exact downloads')
        import subprocess, sys
        subprocess.run([sys.executable, 'verify.py', f'http://127.0.0.1:{server.server_port}/player.html'], check=True)
    finally:
        server.shutdown()
        thread.join()
PY
```

Expected and observed with GCC 12.2 on x86-64 Linux, exit 0 without diagnostics. Both builds printed the same line and all six downloads returned HTTP 200.

```
ok nodes=4 lead=2/3 tx=48 pcm=312 map=72 worker=40
6 exact downloads
```

Expected and observed browser output was `offline ok: native PCM match, duet, late, stale, signal, mute, resume, stop`.

The test checks the fresh WASM build against the embedded bytes, loads the page over loopback HTTP at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, audio-clock labels, gap counts and every rendered buffer against native C++ using SHA-256. All four beats contain signal and every sample stays within ±0.32. Only the third beat changes in either fault mode. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop. Stop detaches the source and resets progress.

## Assembled publication

Chromium passed on loopback HTTP for the standalone and embedded player and from disk for the embedded edition. Each started idle. With networking disabled after load the same PCM, timing and control checks passed in all three contexts. The page and player fit 320, 390 and 1280 CSS pixels. All six expanded sources and the embedded player matched their originals. All eleven downloads matched, including D01. The Labs return target was checked locally. Remote navigation and deployment remain separate.

Both second review clients passed under GCC with undefined behavior checks. Reproduce from the Git checkout in D12/final.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts/D12/reviews
git show 41419f747ebfb1f36922dfce34ce49d6746902af:$root/planner-2/client.cpp | sed 's|D12/v2/contract.hpp|contract.hpp|' > "$tmp/planner.cpp"
git show b41958d7a2205ea3342bd4a1ecac5d11e56abe10:$root/runtime-2/client.cpp > "$tmp/runtime.cpp"
for seat in planner runtime; do
  g++ -std=c++17 -I. -O2 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined "$tmp/$seat.cpp" -o "$tmp/$seat"
  "$tmp/$seat"
done
```

Expected output includes packet=56 for the planner and fanout=4,4 separate=5 for both runtime sizes. Sizes are host observations. No device or wire timing was measured.
