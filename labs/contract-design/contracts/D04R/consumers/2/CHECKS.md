# Local replay

Run both shell blocks in sequence from the consumer directory with Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH. The isolated compile sees only D04R before the example's D01 dependency is installed. The second compile uses the intended sibling layout.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D04R/final"
mkdir -p "$out" "$tmp/D01/final"
git show b6a557dbca673a74bfefd6e4785848857bb40afa:$root/D04R/v2/contract.hpp > "$out/contract.hpp"
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
git show 1849d20afadfa6b5a44754b4488567036c44d024:$root/D01/final/contract.hpp > "$tmp/D01/final/contract.hpp"
cp player.html listen.cpp verify.py examples.cpp support.hpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
./check
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_outcome listen.cpp -o loop.wasm
```

Expected and observed on x86-64 Linux with GCC 12.2, assertions enabled, no compiler diagnostics and exit 0.

```
cut=3 gain=0.50 cycles=256 level=4 routes=104 ticket=16 hit silence late busy failure ok
```

Continue in the staged directory for the local download check.

```sh
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1',0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp','support.hpp','examples.cpp','listen.cpp','player.html','verify.py'):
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

Expected and observed six exact downloads and a passing browser test.

Expected and observed browser output was `offline ok: hit, empty, late, signal, mute, resume, stop`. The test compares a fresh WASM build with the embedded payload and disables networking after local HTTP load. Chromium at 320 CSS pixels showed no horizontal overflow. The test checks each beat of the PCM buffer and the third beat label in all modes. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop. Stop also clears the source and resets progress.

## Assembly

Copy player.html unchanged beside the final page. Include it inline with the following markup and offer the sources and verification script as downloads.

```html
<iframe title="Hear the effect of a late route" src="player.html"
        style="width:100%;height:34rem;border:0"></iframe>
```

The embedded atob argument is the base64 encoding of loop.wasm. The player reuses the consumer's audio controls from D03R and renders this contract's own phrase in listen.cpp. One user gesture starts Web Audio. Changing delivery restarts the phrase. Feedback follows the audio clock and uses the decision exported by WASM. The final index and navigation across the assembled site remain for publication verification.
