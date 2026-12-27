# Replay from the consumer directory

```sh
set -eu
tmp=$(mktemp -d)
root=labs/contract-design/contracts
for pair in D03R/v2:ec162891b90ba722e8bab6e0e0d4f1d51ec1dd71 D02/final:29dfd601b3bfb0fe36403539b1da50f6165921b1 D01/final:1849d20afadfa6b5a44754b4488567036c44d024
do
  dir=${pair%:*}
  mkdir -p "$tmp/$dir"
  git show "${pair#*:}:$root/$dir/contract.hpp" > "$tmp/$dir/contract.hpp"
done
mv "$tmp/D03R/v2" "$tmp/D03R/final"
flags="-std=c++17 -Wall -Wextra -Werror -O2 -I$tmp/D03R/final"
echo '#include "contract.hpp"' | g++ $flags -x c++ -fsyntax-only -
g++ $flags examples.cpp -o "$tmp/check"
"$tmp/check"
nm -S "$tmp/check" | grep -E ' T (solo|trio|meter)_'
cp player.html verify.py examples.cpp support.hpp listen.cpp "$tmp/D03R/final/"
cd "$tmp/D03R/final"
em++ $flags -Oz --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render listen.cpp -o loop.wasm
python3 verify.py
```

Expected and observed with GCC 12.2 x86-64 Linux, assertions enabled, exit 0 and no isolated header diagnostics.

```
ok solo=56 trio=88 slots=4/8 mixer=3 echo=24 meter=32
```

Expected and observed exported prepare, stop and pb for each prefix, rr only for meter. Both voice pb symbols were 86 bytes each, excluding callees. Addresses vary. Assertions cover the values and transitions described in review.md. Keep the three headers isolated from any installed copy.

## Offline player

Use Emscripten 3.1.64 and Python Playwright with Chromium installed. On the lab host source /opt/emsdk/emsdk_env.sh and prepend /opt/browser-venv/bin to PATH before running the shell block. The test compares the embedded bytes with the fresh build, opens the file offline at 320 CSS pixels and taps the gain output with a Web Audio analyser. Expected and observed output follows.

```
offline ok: chord != solo, signal, mute, resume, stop
```

Peak exceeded 0.01 during playback in both modes and after unmute. The measured window reached zero on mute and stop. Stop detached the source and reset progress. This verifies digital output before the device. The pulse display follows the audio context clock.

For assembly copy player.html unchanged beside index.html and include it directly on the page, for example with the following markup. No network fetch is needed inside the player. Keep listen.cpp, examples.cpp, support.hpp and verify.py available for download. The WASM payload is the base64 encoding of loop.wasm inside atob in player.html.

```html
<iframe title="Hear one or three voice slots" src="player.html"
        style="width:100%;height:32rem;border:0"></iframe>
```
