# D10 local verification

Intended URL https://ai.dweomyr.it/minimidi/contracts/D10/ . Local publication verified separately from hosted deployment.

## Build from downloads

Save the seven source and player downloads in D10/final. Save each dependency as contract.hpp under D01/final, D02/final and D03R/final alongside D10. Use a disposable build directory with this layout. From D10/final go directly to Compile and run. The standalone player also runs without a rebuild.

## Reproduce from Git

Run from D10/final with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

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
cp player.html listen.cpp verify.py support.hpp examples.cpp helper.cpp "$out/"
cd "$out"
```

## Compile and run

Use GCC 12.2, Emscripten 3.1.64 and Python Playwright with Chromium on x86-64 Linux.

```sh
set -eu
out=$PWD
flags="-std=c++17 -O2 -Wall -Wextra -Werror -fno-pie"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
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


## Second reviews and assembled page

Run in D10/final from Git. Only the planner include path changes.

```sh
set -e
t=$(mktemp -d)
base=labs/contract-design/contracts/D10/reviews
git show a12fd28493bef408cb159b129daf8d77c1e41780:$base/planner-2/client.cpp | sed 's|D10/v2/contract.hpp|contract.hpp|' > "$t/planner.cpp"
git show e6c453c0634694b061b901355550e9ba65a6618b:$base/runtime-2/client.cpp > "$t/runtime.cpp"
for unit in planner runtime; do
  c++ -std=c++17 -I. -O2 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined "$t/$unit.cpp" -o "$t/test"
  "$t/test"
done
```

Expected and observed under GCC 12.2 with UBSan

```text
rollback=321 retire=321 slots=48 rows=120
stops=221 provider=0 reader=0
```

Serve the folder over loopback. Compare each download to its source, expand all code panels and repeat verify.py's audio checks in the embedded frame over HTTP and from disk with networking disabled. Expected and observed 14 exact downloads, source text matching the files, no viewport overflow at 320, 390 and 1280 CSS pixels, no autoplay, matching PCM and route masks, signal after Play and unmute, silence after Mute and Stop and reset on Stop. Chromium measurements use digital audio with physical output muted. No hardware run.
