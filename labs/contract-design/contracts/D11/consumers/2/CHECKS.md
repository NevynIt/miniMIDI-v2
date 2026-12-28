# Replay on x86-64 Linux

Run from the consumer directory with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D11/final"
mkdir -p "$out"
git show a72e829a8ef26c719d940765f3e17f01019c9892:$root/D11/v2/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
stage_header D03R cdcf44caa919773c02e4480f445d1b9b5e8014ed
stage_header D06 bdf2f69e0ccdee28ad1c06a2ad148d107bcb95e0
stage_header D10 9f8c4f2eeaf93f0e761728ff3ca1c42e88dbed42
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
cp player.html listen.cpp verify.py support.hpp examples.cpp kernel.cpp "$out/"
cd "$out"
g++ $flags -fPIC -shared kernel.cpp -o kernel.so
sha256sum kernel.so
python3 - <<'PY'
from pathlib import Path
import hashlib
expected=bytes.fromhex('362324e9256ebef5b4a0b30790b3bc19cd76b7511e8d57604fcaf069fd216e9f')
actual=hashlib.sha256(Path('kernel.so').read_bytes()).digest()
with open('identity.hpp','w') as f:
    print('#include "support.hpp"',file=f)
    for name,value in [('selected',actual),('trusted',expected)]:
        print('constexpr countin::Build '+name+'{{'+','.join(map(str,value))+'},1};',file=f)
assert actual==expected
PY
g++ $flags examples.cpp ./kernel.so -o check
./check
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_digest,_accent,_diagnose listen.cpp kernel.cpp -o loop.wasm
g++ $flags -fPIC -shared listen.cpp kernel.cpp -o listen.so
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1', 0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp', 'kernel.cpp', 'listen.cpp', 'player.html', 'verify.py'):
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

Expected and observed with Debian GCC 12.2 on x86-64 Linux, exit 0 and seven exact downloads.

```
362324e9256ebef5b4a0b30790b3bc19cd76b7511e8d57604fcaf069fd216e9f  kernel.so
replay only: voices=2 events=51 lead=104 build=36 report=20
4 exact downloads
```

Expected and observed seven exact downloads and `offline ok: native PCM match, cue plans, lead, pin, signal, mute, resume, stop`. The generated identity.hpp is local build output. A different toolchain can change the artifacts. A digest mismatch requires independent review of the new build.

The test compares the embedded bytes with the fresh WASM build, loads the page over loopback HTTP at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, synchronized cue labels and exact PCM against native output. Every sample must lie within ±0.4. The third beat peak must double and the other beats must match. Both rejected choices suppress playback. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop.

## Assembly

Copy player.html unchanged beside index.html and offer the C++ files, CHECKS.md and verify.py as downloads. The browser controls reuse the consumer's D10 player. The embedded atob argument is the base64 encoding of loop.wasm. Use a secure browser context or localhost for Web Crypto. The preview fails closed without digest verification. No network connection is needed after loading.

```html
<iframe title="Check a tactile count-in plan" src="player.html"
        style="width:100%;height:36rem;border:0"></iframe>
```

Local checks cover the player and staged downloads. The site index and cross-page navigation require the assembled publication.
