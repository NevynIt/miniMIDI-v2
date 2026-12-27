# D11 local verification

Intended URL https://ai.dweomyr.it/minimidi/contracts/D11/ . Hosted deployment is separate.

## Build from downloads

Save contract.hpp, support.hpp, examples.cpp, kernel.cpp, listen.cpp, player.html and verify.py in D11/final. Save each dependency as contract.hpp in its own sibling directory D01/final, D02/final, D03R/final, D06/final or D10/final. Use a disposable build directory. From D11/final go directly to Compile and run. The downloaded player also works without rebuilding.

## Reproduce from Git


Run from D11/final with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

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
cp player.html listen.cpp verify.py support.hpp examples.cpp kernel.cpp "$out/"
cd "$out"
```

## Compile and run

Use Debian GCC 12.2 on x86-64 Linux, Emscripten 3.1.64 and Python Playwright with Chromium.

```sh
set -eu
out=$PWD
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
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
7 exact downloads
```

Expected and observed seven exact downloads and `offline ok: native PCM match, cue plans, lead, pin, signal, mute, resume, stop`. The generated identity.hpp is local build output. A different toolchain can change the artifacts. A digest mismatch requires independent review of the new build.

The test compares the embedded bytes with the fresh WASM build, loads the page over loopback HTTP at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, synchronized cue labels and exact PCM against native output. Every sample must lie within ±0.4. The third beat peak must double and the other beats must match. Both rejected choices suppress playback. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop.

## Second reviews and assembled page

From the repository D11/final folder, run both probes with only the planner include redirected.

```sh
set -e
t=$(mktemp -d)
base=labs/contract-design/contracts/D11/reviews
git show 970b290ea01b83da49cc5c7dc5f3de44eb2d1c9e:$base/planner-2/client.cpp | sed 's|D11/v2/contract.hpp|contract.hpp|' > "$t/planner.cpp"
git show ff044453a83b12f0433dfd4f9b86a0e1bc07f27d:$base/runtime-2/client.cpp > "$t/runtime.cpp"
for unit in planner runtime; do
  c++ -std=c++17 -I. -O2 -Wall -Wextra -Werror -fsanitize=undefined -fno-sanitize-recover=undefined "$t/$unit.cpp" -o "$t/test"
  "$t/test"
done
```

Expected and observed under GCC 12.2 with UBSan

```text
restored=replay jobs=96 deadlines=32 node=144
split rejected, job 2 needs 109, stale rejected, replay restored
Node 144 Job 32 Deadline 16 Report 20
```

Serve the folder over loopback. Compare each download to its source, expand all code panels and repeat the audio checks from verify.py in the embedded frame over HTTP and from disk with networking disabled. Expected and observed 16 exact downloads, matching source panels, no viewport overflow at 320, 390 and 1280 CSS pixels, no autoplay, matching PCM and labels, both invalid plans blocked, signal after Play and unmute, silence after Mute and Stop and reset on Stop. Chromium measurements use digital audio with physical output muted. No hardware run.
