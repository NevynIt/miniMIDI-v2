# Local replay

Run from D08/final in the Git worktree with assertions enabled, Emscripten 3.1.64 and Python Playwright with Chromium. On the lab host source `/opt/emsdk/emsdk_env.sh` and prepend `/opt/browser-venv/bin` to PATH.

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

## Using downloads

Open player.html directly for offline playback. For a build, save the six source and player downloads in D08/final. Save D01, D02, D04R and D05 dependencies as contract.hpp in their respective sibling Dxx/final directories. From D08/final use the flags above and start at the examples.cpp compile command. To embed a rebuild replace the base64 argument of atob in player.html with the newly encoded loop.wasm. Run the server and verifier in separate terminals in the build folder.

```sh
python3 -m http.server 8765 --bind 127.0.0.1
# Second terminal
python3 verify.py http://127.0.0.1:8765/player.html
```

## Final checks

Run the [reviewed acceptance probes](acceptance.md) from D08/final in place of D08/v2. Their research link and Git commands refer to the repository. The extra D03R and D06 downloads support the timing probe. Native UBSan and Node WASM matched the documented results. Both Arm object comparisons and 29 R240 rows matched. The second planner client passed at depths two and three. The runtime client applied 10 and released the captured target 4 at revision two.

The assembled page check repeats the verifier's audio assertions with external output muted. It compares all ten local downloads and six dependency headers byte for byte, checks embedded source text and tests the standalone player, the embedded page over temporary loopback HTTP and the offline index at 320, 390 and 1280 CSS pixels. Digital playback and serialized simulations leave physical device timing, remote delivery and speaker output unqualified.

Intended address after coordinator integration and host sync is https://ai.dweomyr.it/minimidi/contracts/D08/. Verification covers local staging only.
