# D04R · Build and verification

Intended URL [miniMIDI Contracts / D04R](https://ai.dweomyr.it/minimidi/contracts/D04R/). Local release candidate. Coordinated index update and authenticated deployment remain separate.

## Immutable inputs

| Artifact | Commit |
|---|---|
| D04R v2 contract.hpp and acceptance.md | b6a557dbca673a74bfefd6e4785848857bb40afa |
| Planner approval | c327e686c83017206721e2c155c67a99a515f65e |
| Runtime approval | 4beb372377732cd907c5cae27935ca91d914a0c3 |
| Consumer approval, examples.cpp, support.hpp, listen.cpp, player.html and verify.py | fb98777f3ac77e18e84966cd5f492ab5c1addf23 |
| D01 final | 1849d20afadfa6b5a44754b4488567036c44d024 |

Followed 47 predecessor commits and compared the copied files byte for byte. The unchanged acceptance.md includes source-checkout paths for earlier probes. For the downloadable edition use the steps below.

## Build and run

Save this edition's files in D04R/final. Save the D01 dependency download as D01/final/contract.hpp under the same parent as D04R. Only the consumer requires D01. Run in D04R/final with GCC 12.2, Emscripten 3.1.64 and Python Playwright with Chromium installed.

```bash
set -e
tmp=$(mktemp -d)
flags="-std=c++17 -O2 -Wall -Wextra -Werror"
echo '#include "contract.hpp"' | g++ $flags -x c++ -fsyntax-only -
g++ $flags examples.cpp -o "$tmp/check"
"$tmp/check"
cp player.html verify.py "$tmp"
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render,_outcome listen.cpp -o "$tmp/loop.wasm"
(cd "$tmp" && python3 verify.py "file://$PWD/player.html")
```

Expected and observed on x86-64 with assertions enabled

```text
cut=3 gain=0.50 cycles=256 level=4 routes=104 ticket=16 hit silence late busy failure ok
offline ok: hit, empty, late, signal, mute, resume, stop
```

The test compares rebuilt WASM bytes with the embedded payload and disables networking after load. The third beat contains signal only in Hit mode. Empty and Late produce different labels and identical silence. All other beats contain signal. The post-gain analyser must exceed 0.01 during playback and after unmute and reach zero during mute and stop. Stop must clear the source and reset progress. This checks digital output before the device.

## Local publication check

Served only the isolated final folder over loopback on a temporary port. Chromium started stopped and passed the audio checks above in both the standalone page and the embedded player with device output muted. The embedded index also passed when opened as an offline file. At 320, 390 and 1280 CSS pixels both documents fit horizontally, including all six expanded source panels. Verified the /minimidi return link target, exact embedded player document and source text, all 11 public file responses, ten relative downloads and the embedded D01 download. No hosted route was changed.

To repeat, run `python3 -m http.server 0 --bind 127.0.0.1` from the final directory. Pass the printed loopback URL ending in /player.html to verify.py in the build directory. Repeat the same interactions and analyser checks inside the index iframe. Expand each source panel and compare the downloads with the pinned files.
