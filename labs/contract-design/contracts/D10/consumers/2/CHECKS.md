# Replay on x86-64 Linux

Run from the consumer directory with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D10/final"
mkdir -p "$out"
git show a7d9919d4dbffd84d6c0d59e0f9a08221f76b871:$root/D10/v2/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
stage_header D03R cdcf44caa919773c02e4480f445d1b9b5e8014ed
flags="-std=c++17 -O2 -Wall -Wextra -Werror -fno-pie"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
cp player.html listen.cpp verify.py support.hpp examples.cpp helper.cpp "$out/"
cd "$out"
g++ $flags -c helper.cpp
for addr in 0x600000 0x700000; do
  g++ $flags -DHELPER_BASE=$addr -no-pie -Wl,--section-start=.pulse=$addr,--section-start=.voice=$(printf "0x%x" $((addr+64))),--section-start=.meter=$(printf "0x%x" $((addr+4096))) examples.cpp helper.o -o check
  objcopy -O binary --only-section=.pulse --only-section=.voice check pulse.bin
  objcopy -O binary --only-section=.meter check meter.bin
  wc -c pulse.bin meter.bin
  objdump -d check | grep 'call.*<pulse>'
  ./check
done
flags='-std=c++17 -O2 -Wall -Wextra -Werror'
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_maskAt listen.cpp helper.cpp -o loop.wasm
g++ $flags -fPIC -shared listen.cpp helper.cpp -o listen.so
python3 - <<'PY'
from http.server import HTTPServer, SimpleHTTPRequestHandler
from pathlib import Path
from threading import Thread
from urllib.request import urlopen
with HTTPServer(('127.0.0.1', 0), SimpleHTTPRequestHandler) as server:
    thread = Thread(target=server.serve_forever)
    thread.start()
    try:
        for name in ('contract.hpp', 'support.hpp', 'examples.cpp', 'helper.cpp', 'listen.cpp', 'player.html', 'verify.py'):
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

Expected and observed with GCC 12.2, exit 0. Both links produced 310 bytes for pulse.bin and 214 for meter.bin. The direct calls were 0x600107 to 0x600000 and 0x700107 to 0x700000. Both printed the same line.

```
ok hash=2608062464 crossings=2 job=16 meter=16 slot=24
```

Expected and observed seven HTTP 200 downloads matching the local files and `offline ok: native PCM match, melody, bass, chord, signal, mute, resume, stop`.

The test checks the fresh WASM build against the embedded bytes, loads the page over loopback HTTP at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, audio-clock labels, route masks and every rendered buffer against native C++ using SHA-256. It also checks beat-three sign changes for the single tones and peak level for the chord. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop. Stop detaches the source and resets progress.

## Assembly

Copy player.html unchanged beside index.html and offer the C++ files including helper.cpp and verify.py as downloads. The browser controls reuse the consumer's D08 player. The embedded atob argument is the base64 encoding of loop.wasm from this build. Play starts Web Audio and changing the mix restarts the phrase. Include the player directly in the final page.

```html
<iframe title="Hear three shared-code voices" src="player.html"
        style="width:100%;height:36rem;border:0"></iframe>
```

Local checks cover the player and staged downloads. The site index and cross-page navigation require the assembled publication.
