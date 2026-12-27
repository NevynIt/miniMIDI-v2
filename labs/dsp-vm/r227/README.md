# R227 · Motion study

[Compare the two rates](https://ai.dweomyr.it/minimidi/dsp-vm/motion227.html). At block zero the pulse rises from 40 to 1280. Switch to Hold 32. All outputs become 40 while the internal trajectory continues. Try the drum follower for an audio-driven example. The detail view scales to each block's minimum and maximum. The CC74 destination is simulated.

## Import FW-P04 v1 for P16

Compile mod.c with mod.h, R204/include (1ce55d19b137), R207 (86442b88bbe4) and R208 (e559e604daeb). See pins for exact manifests. Only sine needs the packed R208 wave.inc table, shared once in SRAM. See take.c for preparation. Reuses R05 timing semantics, R128 slew and follower concept and R159 Fixed16 arithmetic. Follower here uses linear steps and hysteresis. R195-style feedback suppression belongs at the adapter. No transport, UI or MIDI dependency.

- Zero mod227, configure, then reset227 with the desired unsigned phase. Reset clears level, slew history and gate. Otherwise free-running, independent of transport. Step is round(Hz × 2^32 / 48000), inclusive zero through 2^31. Width is the unsigned phase threshold. Pulse is high below it. ENV follows the pulse. FOLLOW rectifies input including saturated negative full scale. INPUT maps external Q15 directly.
- Attack, release and final slew are 1–65535 Q15 steps per sample. Gate uses raw source with 0 ≤ low < high ≤ 32767. Optional signed square precedes Q15 depth, saturated offset and final slew. Only final gate state is published. Hold selects the first mapped value for all 32 outputs and still processes every input. It saves no kernel work.
- Supply a fresh exclusive R207 output lease and a readable input for FOLLOW or INPUT. Call pb227 at 48 kHz, 32 frames, zero events. Publish only on return 32. Invalid configurations return zero before mutation. The optional stub reads one sample per window, maps to unipolar 0–127 and emits at most one changed value. No echo or direct hardware send.

## Acceptance

Run bash build.sh with sibling Firmware packages. Host UBSan covers R207 publication, exact quadrature and pulse, envelope and follower rails, hysteresis, signed curve, slew, invalid settings, reset, MIDI stub and state agreement across rates. Native and WASM replay eight takes (four sources, audio then held, 5 Hz, signed square, slew 40). golden.sha256 pins each concatenated take of 48000 PCM and 48000 modulation int16 samples followed by 1500 rows of three uint32 values (end phase, gate, current CC), little endian. Node independently checks every block phase. Run node browser.cjs for muted checks against the hosted origin. External sign-in required.

Arm Thumb soft ABI -Os -fno-jump-tables freestanding. M0+ / M33 text 572 / 532 B, no undefined imports, data, BSS or heap. Context 52 B, static PB stack 56 B, 64 B per window, optional shared sine 1024 B. Add caller, arena and interrupt margin. Exactly 32 iterations and at most 32 table lookups. No queues. No device timing qualification. Replay shared modulation and reset on adopting desktop, browser and MCU builds. Existing players unchanged.
