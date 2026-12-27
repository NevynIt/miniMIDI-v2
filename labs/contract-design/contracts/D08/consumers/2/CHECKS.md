# Local replay

Run from the consumer directory with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D08/final"
mkdir -p "$out"
git show 2cbc01a0872cbb756144ddc8b7665a0d90189513:$root/D08/v2/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
stage_header D04R 921ae0ce9ee519f2e130042d43241aa90c8d2fc8
stage_header D05 1bc8258189cd4e65068630f8813f5276ddeab685
cp player.html listen.cpp verify.py support.hpp examples.cpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
./check
g++ $flags -fsanitize=undefined examples.cpp -o sanitized
UBSAN_OPTIONS=halt_on_error=1 ./sanitized
cat > null.cpp <<'CPP'
#include "support.hpp"
void probe(rehearsal::Editor& e) { (void)e.step<nullptr>(); }
CPP
for opt in "" "-fsanitize=undefined"; do
  if g++ $flags $opt -fsyntax-only null.cpp 2>error; then exit 1; fi
  grep -q 'step requires a non-null reducer' error
done
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_outcome,_stepAt listen.cpp -o loop.wasm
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

Expected and observed on x86-64 Linux, GCC 12.2, exit 0 with matching plain and sanitized output and six exact downloads.

```
ok level=2 held=2 board=80 editor=48 peer=24 pixels=6
6 exact downloads
```

The size line appeared twice. Both null probes failed with the expected “step requires a non-null reducer” diagnostic. Expected and observed browser output was `offline ok: native PCM match, applied, stale, refused, signal, mute, resume, stop`.

The test checks the fresh WASM build against the embedded bytes, loads the page over loopback HTTP at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, queued and resolved labels, applied step numbers and every rendered buffer against native C++ using SHA-256. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop. Stop detaches the source and resets progress.

## Assembly

Copy player.html unchanged beside index.html and offer the C++ files and verify.py as downloads. The browser controls reuse the consumer's D07 player. The embedded atob argument is the base64 encoding of loop.wasm from this build. Play starts Web Audio and changing the pedal edit restarts the phrase. Include the player directly in the final page.

```html
<iframe title="Hear the rehearsal range edit" src="player.html"
        style="width:100%;height:36rem;border:0"></iframe>
```

Local checks cover the player and staged downloads. The site index and cross-page navigation require the assembled publication.
