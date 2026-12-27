# D02 checks

## Files and build

Use sibling D01/final and D02/final directories. Copy the D01 header linked on the page to D01/final/contract.hpp. Save contract.hpp, examples.cpp and listen.cpp in D02/final. Run these commands from D02/final with GCC 12.2.0, Arm GCC 12.2.1 and Emscripten 3.1.64 active.

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
c++ -std=c++17 -O2 -fsanitize=undefined -fno-sanitize-recover=all examples.cpp -o checked
./checked
em++ -std=c++17 -Wall -Wextra -Werror -O2 examples.cpp -sENVIRONMENT=node -o demo.js
node demo.js
for cpu in cortex-m0plus cortex-m33; do
  arm-none-eabi-g++ -mcpu=$cpu -mthumb -std=c++17 -Wall -Wextra -Werror -Os -c examples.cpp -o "$cpu.o"
  arm-none-eabi-nm -u "$cpu.o"
done
```

All three executable traces matched README.md, including the final release count of one. Node 22.24.0 ran the WASM console example. Both Arm objects reference memset, printf and unwind support. M0+ also references memcpy. Audit linked helpers, stacks and SRAM bank interference before deployment.

I extracted both second review clients with git show at the DECISIONS.md pins under reviews/planner-2 and reviews/runtime-2. The planner include alone changed from D02/v2 to D02/final. Using the native flags above with -I../.. for planner and -I. for runtime, both exited zero. Planner accepted 51, tie velocities 0/97, next offset 0 and stale rejection. Runtime retained velocity 42 on overflow, lifted the pedal at 31 and preserved byte 123 across wrap.

## Rebuild the player

Save index.html alongside listen.cpp. The Python step updates the single embedded module in the downloaded page. The separate WASM file is not needed at playback.

```sh
em++ -std=c++17 -Wall -Wextra -Werror -O3 listen.cpp --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render -o listen.wasm
python3 - <<'PY'
import base64, pathlib, re
page = pathlib.Path('index.html')
data = base64.b64encode(pathlib.Path('listen.wasm').read_bytes()).decode()
text, count = re.subn("const bytes='[^']+';", "const bytes='"+data+"';", page.read_text())
assert count == 1
page.write_text(text)
PY
```

SHA-256 digests

```text
199d290a3a7a19b5bced53686505701079083269e05d42e7255b399855207225  D01/final/contract.hpp
1aaa0884873ff037091d1f3f20b3ec6b014fd4dd66cc4365b4cd0e145e6288cf  D02/final/contract.hpp
1f97314a4b901f043e0ee6a424b941d5337405ae6cce15e6c3a8a42d4a693006  examples.cpp
e8691ca8b9a604dd358d079968dfbb135bda36e0e2895ecb35543e6f7687b966  listen.wasm
```

## Listening checks

[Hosted D02](https://ai.dweomyr.it/minimidi/contracts/D02/) uses the existing Labs route. The authenticated Contracts route serves this page from the standalone Contracts tree. The separate D01 dependency comes from ../D01/contract.hpp on this host. The standalone HTML needs no network to play.

A Node probe extracted the embedded WASM, initialized it and ran render for gate lengths 1–4 with melody off and on. The chord plane contained sound on exactly 4, 8, 12 and 16 steps respectively. Disabling melody zeroed its entire plane and preserved every chord sample. Peak positive PCM values were 18476 and 6656. Gate lengths 0 and 5 returned null.

Chromium 134.0.6998.35 used a synthetic audio clock with --disable-audio-output. An AnalyserNode in parallel at the master output sampled 16384 frames. With file networking disabled, no context existed before Play. Default peak was about 0.164. Positions advanced together. The shortest gate and isolated chord showed four active cells and no melody cells. Mute and Stop each reached zero after the fade and analysis window. Unmute and restart restored signal. Stop cleared position. No speakers, hardware transport or physical latency were tested.

Both the offline file and hosted origin passed at widths 320, 390 and 1280 CSS pixels. Expanding every source section caused no page overflow. Embedded header, example, listening client and README matched disk. The seven hosted files and relative downloads of both headers and both C++ clients matched the local bytes. Keyboard Enter on the brand navigated to /minimidi. The external URL returned an authentication redirect, so browser verification used the origin.
