# Replay locally

Run from D07/final in the Git worktree with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
out="$tmp/D07/final"
mkdir -p "$out"
git show c8c33cc40eaa15ea1b3ab89dc3b68b2c3686bdb0:$root/D07/v2/contract.hpp > "$out/contract.hpp"
stage_header(){
  mkdir -p "$tmp/$1/final"
  git show "$2:$root/$1/final/contract.hpp" > "$tmp/$1/final/contract.hpp"
}
stage_header D01 1849d20afadfa6b5a44754b4488567036c44d024
stage_header D04R 921ae0ce9ee519f2e130042d43241aa90c8d2fc8
stage_header D05 1bc8258189cd4e65068630f8813f5276ddeab685
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -I"$out" -x c++ -fsyntax-only -
cp player.html listen.cpp verify.py support.hpp examples.cpp "$out/"
cd "$out"
g++ $flags examples.cpp -o check
./check
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_outcome,_readyAt listen.cpp -o loop.wasm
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

Expected and observed on x86-64 Linux, GCC 12.2, exit 0 without compiler diagnostics and six exact downloads and a passing browser run.

```
ok wraps=2 blocks=256 mono=6376 stereo=6376 take=6376 peaks=1192 revision=8
6 exact downloads
```

Expected and observed browser output was `offline ok: native PCM match, normal, buffered, missed cue, signal, mute, resume, stop`.

The test checks the fresh WASM build against the embedded bytes, loads the page over loopback HTTP at 320 CSS pixels and disables networking. It checks the Labs link target, horizontal fit, audio-clock labels, current ready count and every rendered buffer against native C++ using SHA-256. A post-gain analyser measured peak above 0.01 during playback and after unmute, zero on mute and after Stop. Stop detaches the source and resets progress.

## Using downloads

For playback open player.html directly. For local builds place the six source and player downloads in D07/final. Save D01, D04R and D05 dependencies as contract.hpp in each sibling Dxx/final directory. Use the compiler commands above starting at the examples.cpp build, with the same flags. Replacing the base64 argument of atob in player.html embeds a newly compiled loop.wasm. To rerun the comparison, serve the build directory on loopback and run verify.py from that directory in a second terminal.

```sh
python3 -m http.server 8765 --bind 127.0.0.1
# Second terminal
python3 verify.py http://127.0.0.1:8765/player.html
```

## Final checks

Run the [reviewed acceptance probes](acceptance.md) from D07/final in place of D07/v2. Their research link and Git commands refer to the repository. The extra D02, D03R and D06 downloads support these checks. Native UBSan and Node WASM matched the documented results. Both Arm object comparisons and eight R279 trace cases matched. The second planner probe reported nominal 9, primed 7 and shifted 5. The runtime probe closed with zero ready, then verified stale publication rejection.

The assembled page check repeats the verifier's audio assertions in Chromium with external output muted. It compares all ten local downloads and six dependency headers byte for byte, checks embedded source text, and tests the standalone player, the embedded page over temporary loopback HTTP and the offline index at 320, 390 and 1280 CSS pixels. No speaker, physical storage, timing, power-loss durability or duplex hardware qualification.

Intended address after coordinator integration and host sync is https://ai.dweomyr.it/minimidi/contracts/D07/. Verification covers local staging only.
