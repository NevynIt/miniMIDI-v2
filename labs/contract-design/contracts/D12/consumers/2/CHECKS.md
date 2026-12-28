# Replay locally

Run from the consumer directory with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D12/final"
mkdir -p "$out" "$tmp/D01/final"
git show 70b75eeac448d32d28d97efc2cfab1c1996a0823:$root/D12/v2/contract.hpp > "$out/contract.hpp"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
cp player.html listen.cpp verify.py examples.cpp support.hpp "$out/"
cd "$out"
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

## Assembly

Copy player.html unchanged beside index.html and offer the C++ files and verify.py as downloads. The browser controls reuse the consumer's D10 player. The embedded atob argument is the base64 encoding of loop.wasm from this build. Play starts Web Audio and changing the simulated delivery restarts the phrase. Include the player directly in the final page.

```html
<iframe title="Hear a remote worker miss a beat" src="player.html"
        style="width:100%;height:36rem;border:0"></iframe>
```

Local checks cover the player and staged downloads. The site index and cross-page navigation require the assembled publication.
