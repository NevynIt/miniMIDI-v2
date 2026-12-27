# D04 · Build and verification

[Hosted D04](https://ai.dweomyr.it/minimidi/apc-emulator/contracts/D04/) · reviewed revision 412304002da6ad085e61a57fb3d810debc75ef25

Keep the four contract.hpp files in D01/final, D02/final, D03/final and D04/final under one contracts directory. See README.md for exact pins. Put both C++ clients beside the D04 header and run from D04/final.

```sh
c++ -std=c++17 -Wall -Wextra -Werror examples.cpp -o demo
./demo
em++ -std=c++17 -Wall -Wextra -Werror -O2 examples.cpp -sENVIRONMENT=node -o demo.js
node demo.js
em++ -std=c++17 -Wall -Wextra -Werror -O3 listen.cpp --no-entry -sSTANDALONE_WASM -sEXPORTED_FUNCTIONS=_render -o listen.wasm
```

Replace the quoted const bytes payload in index.html with the single-line base64 encoding of listen.wasm to rebuild the embedded player. The script initializes the standalone module and passes level 1–4 and a readiness flag to render. A null result signals failure. Success returns two consecutive 92160-sample planes.

## Native results

```text
Tracks dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
Rhythm dry 16384 wet 8192 off -4096 absent 0 late 0 busy 1
refused hidden 1 retired 0
queue 56 ticket 16 clip 16 packed 96
```

GCC 12.2.0 on x86-64 returned zero, also with -O2 -fsanitize=undefined -fno-sanitize-recover=all. The standalone boundary excerpt exited zero. Emscripten 3.1.64 and Node 22.24.0 matched the console trace except for the last line, queue 36 ticket 12 clip 8 packed 96. Both pinned pass-two clients ran successfully against v2 with strict C++17 warnings. The planner observed 2400, 1800 and a silent frame 31. Runtime observed 9000, 7000 and a silent frame 7.

Arm GCC 12.2.1 object checks used

```sh
for cpu in cortex-m0plus cortex-m33
do
  arm-none-eabi-g++ -std=c++17 -mcpu=$cpu -mthumb -Os -fno-exceptions -fno-rtti -Wall -Wextra -Werror -c examples.cpp -o "$cpu.o"
  arm-none-eabi-nm -u "$cpu.o"
done
```

Both reference memset and printf, M0+ also memcpy. Audit linked helper costs separately from printing. Keep playback code, stack, active clips and data in internal SRAM.

## Limits

Repeat cutoff and failed launch checks across desktop, WASM, Pi, mobile and both MCU families. V04 and V07 must establish service cadence, concurrent handoffs, DMA safety and timing. V08 still needs repeated and missing R200 flips, sustained lane B, independent Tracks polyphony, choke, automation and compensated remote timing. The two profiles here use synthetic fixtures.

## SHA-256

```text
a0fcab1f5e0c655292a0c578edd23d585d52c4cac93eab057e61c53d95ad7401  contract.hpp
23aabf796d14d4621e5a9192f32e9b9616b5e8c87e514605cdea28b3e9777aeb  examples.cpp
e43653e28feac59dda3b15f18e1c5dbd385f9ddc2973fc4fb05da77aa63dcab5  listen.wasm
```

## Browser and publication

Chromium 134.0.6998.35 tested the offline file with networking disabled and the existing static route on port 8103 at 320, 390 and 1280 CSS pixels. No audio context started before Play. An analyser on the master output measured a peak of 0.09872 dry and about 0.02468 at quarter gain with the late rim. Both indicators advanced together. The late plan showed eight kick steps and no rim steps. Mute and Stop each settled to zero. Unmute and restart restored audio. Stop cleared position. This measures the browser graph before any physical speaker.

The embedded WASM returned positive dry peaks of 10112 and 9739 for kick and rim. All four levels matched the fixed rounding rule sample by sample. Late delivery zeroed the rim plane and preserved the kick. Invalid levels and flag returned null.

Checked the Labs return link, all source panels expanded without page overflow, exact embedded C++ sources and README, and relative downloads of four headers and two clients. The seven served public files matched local bytes. The handoff stays outside the static site.
