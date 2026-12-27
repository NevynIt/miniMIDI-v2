# R248 · Hat trick

[Play the kit](https://ai.dweomyr.it/minimidi/dsp-vm/kit248.html). Step from block 187 to 188. With choke enabled the closed hat cuts the open one and the kick continues. Disable choke to keep both hats. Revisit seed 19 to reproduce the waveform.

## FW-P12 v1 import

Compile kit.c with kit.h and R230 pcm.c (6cad0aa59f91). Include R204/include (1ce55d19b137), R207 (86442b88bbe4), R208 (e559e604daeb), R229 (e871644d149c). See pins for manifest hashes. Use R229 synth.c with section GC for p229_wave or the same shared R208 SRAM table. No player, file, UI or storage calls. take.c is a separate example and builds a synthetic 6144-frame mono PCM16 snare in memory before rendering. Replace that view with prepared 48 kHz PCM16/24 using R230 channel selection.

Zero a kit248, bind wave and snare view, set four 0–100 trims and choke 0/1, then call reset248 with a seed (zero selects one). Reset stops all lanes and clears counters. Bind a fresh mono R207 output lease per call. Call pb248 with 0–4 ordered note messages at the start of a 32-frame 48 kHz window. Only publish on 32. Invalid configurations or messages return zero before mutation. Keep assets resident until hits finish.

| GM channel 10 keys | Lane | Default demo trim |
|---|---|---:|
| 35, 36 | FM kick diving from 150 toward 50 Hz | 75 |
| 38, 40 | Prepared snare one-shot | 90 |
| 42, 44 | Short differenced noise | 36 |
| 46 | Long differenced noise | 55 |

This is a GM subset. Other keys and channels, Note Off and zero-velocity On are ignored. One hit per lane. Following R200, replacement cuts that lane before starting its new hit, even for an unavailable sample. Dropped samples increment misses. Choke additionally links both hat lanes. Cuts are immediate and can click. Last attack wins within a window. With choke off four hits can overlap, with choke on three from a fresh start. Switching choke affects future attacks. Trims apply to sounding hits. As in R178 the trim scale is linear. Gain is velocity × trim / 32768 to leave mix headroom. R159 pitch dive and xorshift noise adapted with R229 FM2 and separate lane state. Only hat attacks advance the shared seed.

## Acceptance and resources

Run bash build.sh with sibling Firmware packages. Host UBSan checks R207 publication, both choke directions, four hits, same-lane retrigger, missing snare isolation, zero/half/full and invalid trim, mapping, seed repeatability, decay and five-event rejection. Following R175 balance work, evidence.txt includes isolated peak and sum of squared samples over 32800 frames at velocity 127 and demo trims. These are digital checks only. golden.sha256 pins three renders (choke off/on at seed 19, on at 20), each 48000 little-endian int16 samples and 1500 rows of three uint32 values (active mask, cumulative cuts, open-hat level). Node verifies WASM parity. Run node browser.cjs for muted checks against the hosted origin. External sign-in required.

At most four triggers, 128 lane contributions, 64 kick table lookups and one R230 call per block. No heap or queue. Arm Thumb soft ABI -Os -fno-jump-tables text 1068 / 1096 B on M0+ / M33 plus R230 552 / 524 B. Zero data/BSS. Instance 124 B, shared table 1024 B, fixture PCM 12288 B, output 64 B. Static stack chain 400 B on each including R230 before caller, lease and interrupts. No physical timing qualification. Recheck placement and replay drum balance, sample retrigger, Panic and release before adoption on desktop, browser and MCU. Existing players unchanged.
