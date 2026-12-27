# Local replay

Run from the consumer directory with assertions enabled. Use Emscripten 3.1.64 and Python Playwright with Chromium installed. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D05/final"
mkdir -p "$out" "$tmp/D01/final" "$tmp/D04R/final" "$tmp/D02/final"
git show 1dabf903d4132f841c0411a51803c077ef91de99:$root/D05/v2/contract.hpp > "$out/contract.hpp"
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
git show 921ae0ce9ee519f2e130042d43241aa90c8d2fc8:$root/D04R/final/contract.hpp > "$tmp/D04R/final/contract.hpp"
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
git show 29dfd601b3bfb0fe36403539b1da50f6165921b1:$root/D02/final/contract.hpp > "$tmp/D02/final/contract.hpp"
cp player.html listen.cpp verify.py examples.cpp support.hpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
./check
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_outcome listen.cpp -o loop.wasm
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

Expected and observed with GCC 12.2 on x86-64 Linux, no compiler diagnostics, exit 0 and six exact downloads and a passing browser run.

```
ok range=2048 audio=600 pulse=9 lane=56 tile=10 controls=16/28
6 exact downloads
```

Expected and observed browser output was `offline ok: native PCM match, full, short, removed, signal, mute, resume, stop`. The test compares the embedded bytes with the fresh build, loads the local HTTP page at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, audio-clock labels and every rendered buffer against native C++ using SHA-256. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop. Stop also detaches the source and resets progress.

## Assembly

Copy player.html unchanged beside index.html and offer the C++ files and verify.py as downloads. The reusable browser controls come from the consumer's D04R player. The embedded atob argument is the base64 encoding of loop.wasm from this build. Play starts Web Audio and changing the simulated outcome restarts the phrase. Include the player directly in the final page.

```html
<iframe title="Hear the effect of an incomplete sample read" src="player.html"
        style="width:100%;height:34rem;border:0"></iframe>
```

Local checks cover the player and staged downloads. The complete site index and cross-page navigation require the assembled publication.
