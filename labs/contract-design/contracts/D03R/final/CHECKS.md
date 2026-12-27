# D03R · Build and verification

Canonical destination [miniMIDI Contracts / D03R](https://ai.dweomyr.it/minimidi/contracts/D03R/). Local release candidate only. Authenticated deployment, hosted checks and index update pending coordinator verification.

## Exact inputs

| Artifact | Commit |
|---|---|
| D03R v2 contract.hpp and acceptance.md | ec162891b90ba722e8bab6e0e0d4f1d51ec1dd71 |
| Planner approval | b25dc33f744afca4cc5311deb4b643993fe0142a |
| Runtime approval | e48a5b8b2e44709ad36e1d4d711c3909b3d7165e |
| Consumer approval, examples.cpp, support.hpp, listen.cpp, player.html and verify.py | d4acdf0610fddeca409197b426f76d48073d85ce |
| D03 audit coverage.csv | 358866cc21ad0c46d3907133539fc1e47bf44939 |
| D01 final | 1849d20afadfa6b5a44754b4488567036c44d024 |
| D02 final | 29dfd601b3bfb0fe36403539b1da50f6165921b1 |

Verified 38 predecessor commits through handoffs and compared copied bytes. The immutable [acceptance record](acceptance.md) includes historical first-pass probes and repository links intended for the source checkout. Use the instructions below for this edition.

## Build from downloads

Place this page's files in D03R/final. Save the two dependency downloads as D01/final/contract.hpp and D02/final/contract.hpp under the same parent as D03R. For a repository checkout the sibling headers already exist. Run in D03R/final with GCC 12.2, Emscripten 3.1.64 and Python Playwright with Chromium installed.

```bash
set -e
tmp=$(mktemp -d)
flags="-std=c++17 -Wall -Wextra -Werror -O2"
echo '#include "contract.hpp"' | g++ $flags -x c++ -fsyntax-only -
g++ $flags examples.cpp -o "$tmp/check"
"$tmp/check"
cp player.html verify.py "$tmp"
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render listen.cpp -o "$tmp/loop.wasm"
(cd "$tmp" && python3 verify.py)
```

Expected and observed on x86-64 with assertions enabled

```text
ok solo=56 trio=88 slots=4/8 mixer=3 echo=24 meter=32
offline ok: chord != solo, signal, mute, resume, stop
```

The standalone test compares rebuilt module bytes with the embedded payload and checks the digital gain output in offline Chromium at 320 CSS pixels. It requires different first 512 samples between modes, peak above 0.01 during playback and after unmute, zero on mute and stop, and reset progress. This measures the signal before device output.

## Local page checks

Served just the final folder on an ephemeral loopback port. Chromium checked the standalone player and the embedded player with device output muted. Both started stopped, advanced progress after Play, changed PCM on slot selection, muted to zero, resumed and stopped at zero with progress reset. The embedded page also passed from a local file with networking disabled. At 320, 390 and 1280 CSS pixels the document and player fit the viewport horizontally, including with source panels open on the main page.

Compared all 12 public file responses with local bytes. Opened all six source panels and checked exact text. Downloaded all 11 relative files including examples.cpp and both embedded dependency headers and compared their bytes. The top-left link targets /minimidi. Authenticated navigation and origin policy remain hosted checks.

To repeat, serve the folder with `python3 -m http.server 0 --bind 127.0.0.1` and open the printed port. Run the interaction sequence in verify.py on player.html and in the iframe of index.html. Inspect the gain output with the same analyser, expand each source panel, and compare downloads against the pinned files. The player source is embedded verbatim as the iframe document. The standalone file enables independent checking.
