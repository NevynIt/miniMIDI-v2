# Reproduce the final build

[Hosted D03](https://ai.dweomyr.it/minimidi/apc-emulator/contracts/D03/) · reviewed revision 920eb177d50a33d562777ef9ecd171c3bf7ea913

Place the D01 and D02 headers in D01/final and D02/final respectively. Use their exact README pins. Put contract.hpp, examples.cpp and listen.cpp in D03/final under the same parent and run there. Each header keeps its original filename. No device SDK is needed for desktop playback generation.

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
em++ -std=c++17 -Wall -Wextra -Werror -O2 examples.cpp -sENVIRONMENT=node -o demo.js
node demo.js
em++ -std=c++17 -Wall -Wextra -Werror -O3 listen.cpp --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render -o listen.wasm
```

GCC 12.2.0 on x86-64, Emscripten 3.1.64 and Node 22.24.0 returned zero. To rebuild the embedded audio, replace the quoted base64 payload of const bytes in index.html with the single-line base64 encoding of listen.wasm. The page initializes the standalone module and calls render with voice count and melody enable. Each of the two consecutive planes has 92160 signed 16-bit samples.

## Native results

```text
solo 4096 stolen 2048 pedal 2048 tail 1024 end 0
trio 6144 velocity 63
matched 32 frames; mono 288 trio 312 table 320 bytes
Tracks retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
Rhythm retrigger 1100 flip 2100 CC 1100 missing 100 choke 2100 bus 3622
fault frame 30 3232 delayed 0 MIDI 0
lamp 1 fixed half 0 float half -1
```

WASM matched except for job sizes 280 and 300. Repeated the native build with -O2 -fsanitize=undefined -fno-sanitize-recover=all for default fixed gain, -DD03_REAL=float and -DD03_REAL=double. Output matched. This switch changes gain arithmetic only. Choose and audit a profile per build. Both independent C++17 clients passed with their pinned includes. Planner saw 51 retained events, zero after discard, 51 source events and silent history. Runtime saw fault 4, prefix 4096, history 0 and restart 0/8192.

Arm GCC 12.2.1 object checks used the following command for cortex-m0plus and cortex-m33. Repeated M33 with -mfpu=fpv5-sp-d16 -mfloat-abi=hard -DD03_REAL=float.

```sh
arm-none-eabi-g++ -std=c++17 -mthumb -mcpu=cortex-m0plus -Wall -Wextra -Werror -fno-exceptions -fno-rtti -Os -c examples.cpp
arm-none-eabi-nm -u examples.o
arm-none-eabi-nm -S examples.o
```

trio_pb bodies occupied 26/24/24 bytes respectively, excluding callees. Undefined symbols were memcpy, memset and printf. Keep playback code, linked helpers, tables, clips, state and stack in internal SRAM on MCU. Check stopped reset temporaries and separately budget synchronization, interrupts, contention, overrun and DMA retirement.

## Listening and publication

Embedded WASM returned positive chord peaks 3880, 7760 and 11640 for one through three voices. The melody peaked at 2360. Disabling it zeroed its plane while preserving the chord. Invalid voice counts zero and four and melody flag two returned null.

Chromium 134.0.6998.35 ran the offline file and the static route on port 8103 at 320, 390 and 1280 CSS pixels. Play required a click. A Web Audio analyser at the master output measured a peak near 0.127 on the first offline pass. Both position indicators advanced. Selecting solo and disabling the melody changed the display and retained nonzero audio. Mute and Stop each measured zero after settling. Unmute and restart restored sound. Stop reset position. All source panels opened without document overflow. Compared served HTML and six public files with local bytes, checked embedded source and followed relative downloads for the three headers and both C++ clients. The Labs brand returns to /minimidi.

## Limits

Browser checks measure the graph before the physical speaker. No hardware deadline, concurrent service or device equivalence claim. Repeat fault isolation, stealing and rounding across desktop, WASM, Pi Zero, mobile and both MCU families in V02/V03. Tracks and Rhythm use synthetic fixtures and a previously rendered chord. V08 still needs sustained independent polyphony with repeated R200 flips through frame 24000, missing hits, stale releases, choke, automation and compensated remote replay. Neither file conversion nor restricted export is implemented.

## SHA-256

```text
97ecb3b8f07149097ad0064f1da5ee4bf91e3321c31d7e015a9c74bff9c8e56e  contract.hpp
e51e3e7373e1f71f5c2aaafbbd7f60bc458d4291212218a3cfaa9b7a9e7f128d  examples.cpp
eb0c6930c17bd357e9031246dc48972a218529e5590dc33e19d74b932e8d574e  listen.wasm
```
