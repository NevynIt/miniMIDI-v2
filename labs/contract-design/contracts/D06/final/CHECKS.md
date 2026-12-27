# Local replay

Run from the final folder in the Git worktree with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D06/final"
mkdir -p "$out"
git show 9d1424a4071ea240fcac1e7ade44c87169586e81:$root/D06/v2/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D02 29dfd601b3bfb0fe36403539b1da50f6165921b1
stage_header D03R cdcf44caa919773c02e4480f445d1b9b5e8014ed
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
cat > "$tmp/narrow.cpp" <<'CPP'
#include "contract.hpp"
using namespace minimidi::timing;
struct Client { Result narrow(std::uint32_t) noexcept { return Result::ok; } };
Client client;
auto entry = Entry::bind<&Client::narrow>(client, 10);
CPP
if g++ $flags -I"$out" -fsyntax-only "$tmp/narrow.cpp" 2>"$tmp/error"; then exit 1; fi
grep -q 'bind a Result member' "$tmp/error"
stage_header D04R 921ae0ce9ee519f2e130042d43241aa90c8d2fc8
stage_header D05 1bc8258189cd4e65068630f8813f5276ddeab685
cp player.html listen.cpp verify.py support.hpp examples.cpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
./check
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_outcome listen.cpp -o loop.wasm
g++ $flags -fPIC -shared listen.cpp -o listen.so
python3 - <<'PY'
import subprocess
try:
    subprocess.run(['./check', 'stall'], capture_output=True, timeout=1)
except subprocess.TimeoutExpired as e:
    assert e.stdout == b'entered\n'
    print('stalled entry terminated externally')
else:
    raise AssertionError('stall returned')
PY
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

Expected and observed on x86-64 Linux, GCC 12.2, exit 0 with six exact downloads and a passing browser run.

```
ok period=100000 snapshot=2 miss late core=32 entry=24 cadence=16
stalled entry terminated externally
6 exact downloads
```

The stall argument deliberately never returns. Use only the bounded subprocess above. Its one-second timeout tests containment on the host. It measures no device deadline. Local publication checks cover staged sources for this pass.

The intentionally narrowed member failed compilation with the expected “bind a Result member” diagnostic. Expected and observed browser output was `offline ok: native PCM match, normal, retry, missed cue, signal, mute, resume, stop`.

The test checks the fresh WASM build against the embedded bytes, loads the page over loopback HTTP at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, audio-clock labels and every rendered buffer against native C++ using SHA-256. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop. Stop detaches the source and resets progress.

## Using downloads

Create D06/final for the six source and player files. Save each dependency download as contract.hpp inside its own sibling D01/final, D02/final, D03R/final, D04R/final or D05/final directory. From D06/final run the following with the tools above. Keep assertions enabled. The prebuilt standalone player also works without a compiler. To rebuild the player after an edit, replace the base64 argument of atob in player.html with the newly compiled loop.wasm encoded as one base64 line.

```sh
flags="-std=c++17 -Wall -Wextra -Werror -O2"
g++ $flags examples.cpp -o check && ./check
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_outcome listen.cpp -o loop.wasm
g++ $flags -fPIC -shared listen.cpp -o listen.so
python3 -m http.server 8765 --bind 127.0.0.1 &
pid=$!
# Once the server is listening
python3 verify.py http://127.0.0.1:8765/player.html
kill "$pid"
```

## Final checks

Run the [acceptance probes](acceptance.md) from D06/final in place of D06/v2. The original matrix link refers to the repository. Host UBSan and Node WASM passed, 40 timing rows matched and 32 of 64 bank spans exceeded the diagnostic threshold. Both Arm object comparisons matched. Five invalid signatures failed as expected. The planner and runtime clients observed blocks 8589934612 and 1099511627784.

The release check compares every relative download and the five embedded dependency headers byte for byte. It repeats the verifier's audio checks inside the embedded player over loopback HTTP and from the offline index, checking layout at 320, 390 and 1280 CSS pixels. The standalone player is also tested over loopback. Browser output is muted externally during testing.

Intended address after coordinator integration and host sync is https://ai.dweomyr.it/minimidi/contracts/D06/. Local verification covers the isolated folder only.
