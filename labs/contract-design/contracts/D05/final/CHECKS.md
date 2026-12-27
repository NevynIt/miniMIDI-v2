# D05 · Build and verification

Intended URL [miniMIDI Contracts / D05](https://ai.dweomyr.it/minimidi/contracts/D05/). Isolated local release candidate. Catalogue integration and hosted sync remain separate.

## Immutable inputs

| Artifact | Commit |
|---|---|
| D05 v2 contract.hpp and acceptance.md | 1dabf903d4132f841c0411a51803c077ef91de99 |
| Planner approval | 62bbce80c100dab9dc0cf1430d1d7233e0a555bf |
| Runtime approval | 88385b6c6a59e7b97cfd4192d29410328352ae27 |
| Consumer approval, examples.cpp, support.hpp, listen.cpp, player.html and verify.py | 28043f49eab0256f1ddb58678cf990737d292d07 |
| D01 final | 1849d20afadfa6b5a44754b4488567036c44d024 |
| D04R final | 921ae0ce9ee519f2e130042d43241aa90c8d2fc8 |
| D02 final for consumer sessions | 29dfd601b3bfb0fe36403539b1da50f6165921b1 |

Verified 56 predecessor commits through handoffs and compared copied bytes. The unchanged acceptance.md uses repository paths for earlier probes. Use these instructions for the downloadable edition.

## Build and run

Save this edition's files in D05/final. Save each dependency download under the same root as D01/final/contract.hpp, D04R/final/contract.hpp and D02/final/contract.hpp respectively. Run from D05/final on Linux with GCC 12.2, Emscripten 3.1.64 and Python Playwright with Chromium installed.

```bash
set -e
tmp=$(mktemp -d)
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -x c++ -fsyntax-only -
g++ $flags examples.cpp -o "$tmp/check"
"$tmp/check"
cp player.html verify.py "$tmp"
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_outcome listen.cpp -o "$tmp/loop.wasm"
g++ $flags -fPIC -shared listen.cpp -o "$tmp/listen.so"
(cd "$tmp" && python3 verify.py "file://$PWD/player.html")
```

Expected and observed on x86-64 with assertions enabled

```text
ok range=2048 audio=600 pulse=9 lane=56 tile=10 controls=16/28
offline ok: native PCM match, full, short, removed, signal, mute, resume, stop
```

The test compares fresh WASM bytes with the embedded module and all three rendered PCM buffers against native C++. Every beat has signal. The first two beats match in every mode. Both later beats differ after successful collection. Short read and removal produce identical audio with different labels. The post-gain analyser must exceed 0.01 during playback and after unmute and reach zero during mute and stop. Stop clears the source and resets progress.

## Local page verification

Served only the isolated final folder over loopback on a temporary port. Chromium started stopped and passed the audio, PCM and position checks in the standalone player and the embedded index with device output muted and networking disabled after load. The embedded index also passed offline from a local file. At 320, 390 and 1280 CSS pixels the player and document fit horizontally with all six source panels expanded. Verified the /minimidi return target, exact iframe source and source panels, all eleven public file responses, ten relative downloads and three embedded dependency downloads.

To repeat, serve the folder with `python3 -m http.server 0 --bind 127.0.0.1`. Use the printed loopback address ending in /player.html as the URL argument to verify.py from the temporary build folder. Repeat its interactions inside the index iframe and compare each download against the pinned source. Hosted navigation and deployment were outside this check.
