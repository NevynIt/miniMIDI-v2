# R98 · NIGHT 8 concert bank

[Play and compare](https://ai.dweomyr.it/minimidi/mmedia/#r98) · [SD folder](stage/) · [Embedded image](flash/BANK.BIN) · [Decoder](mmb1.hpp) · [Example](example.cpp) · [Checksums and vectors](vectors.json)

All sounds are generated under the [MIT license](stage/LICENSE.TXT), copyright 2026 NevynIt. [Source](sounds.mjs) checks the original [R46](../r46/originals.js) file lengths and CRCs, interpolates 22,050 Hz to 24,000 Hz at 147/160 input frame per output frame and tapers the tails. Rim, bell and wood use new resonators. Crash layers Ride and Open. The samples carry no clock, score, loops or tempo. A 120 BPM performance can change speed without retuning them.

| Image | Entries | Bytes including table | Limit | Payload CRC32 | Whole file CRC32 |
|---|---:|---:|---:|---|---|
| SD | 10 | 64,648 | 65,536 | afc94874 | bf5ab681 |
| Flash | 9 | 16,252 | 16,384 | 332effb1 | 3cc6d644 |

**Object Store** can take exactly `stage/` into a fresh directory on approved media. Keep `BANK.BIN` and `LICENSE.TXT` together. Only the bank enters the SRAM arena. Verify the file length and CRC from the table to identify this particular release. The other folders are for integration and tests. The builder never opens a card.

## Reproduce from labs/mmedia

Node 22.12+ alone builds into a new local directory. Existing destinations are refused.

```sh
out=$(mktemp -d)
node r98/pack.mjs "$out/concert"
(cd "$out/concert" && sha256sum -c SHA256SUMS)
bash r98/check.sh
```

The last command checks the pinned images and vectors, rebuilds the WASM reader, runs native sanitizer tests against APC Live at `7abeff13487f` and compiles the consumer example for Cortex-M33. It uses Git, tar, Make, the vendored Lua 5.4.8, GCC 12, Arm GNU tools and the Labs WASM clang++ (override with `WASM_CXX`). It creates no build files in other labs.

## One player on Alpha

Use the generated `embedded.hpp` and [mmb1.hpp](mmb1.hpp) with C++17. Call `mmb1::decode(bytes, length, bank)` once per immutable image outside rendering. Only publish a successful bank at a block boundary. A rejection leaves the destination unchanged. Preserve both the descriptor and backing store until all its voices release. Fall through per ID from SD to flash to Live's synth. Missing Halo in flash is intentional.

- `bank.find(id)` returns a sample pointer or null. Read `s->at(i)` as signed PCM16 for `0 <= i < s->frames`. Reads past the end yield zero. `s->pcm` points to LE bytes. The base pitch of a melodic voice is `s->root`.
- For a drum use `sound = live::drumSound(kit, key)`, ID `sound % 8` and pitch ratio `mmb1::tuning_q7[sound / 8] / 128` at strike time. Drum roots 36–43 are labels. Apply tuning once. IDs 0–7 are kick, snare, hat, rim, tom, bell, wood, crash. ID 8 Reed is C4 (60), ID 9 Halo is C5 (72). At unity pitch advance 0.5 source frames per 48 kHz output frame.
- To prove SD identity, isolate Halo at note 72, velocity 127, before gain and FX. Expect 5,568 PCM16LE frames, CRC32 `02e54042`. The linear 48 kHz reference gives 11,136 frames and `4ba09cca`. A held synth or a drum alone cannot prove Halo came from SD.

## MMB1 v1 contract

All fields are little-endian. Header offsets 0, 4, 6, 8, 12 hold ASCII `MMB1`, u16 version 1, u16 count 1–10, u32 total bytes and u32 CRC-32/ISO-HDLC over [16, EOF), including the entries. ASCII `123456789` gives `cbf43926`. Each 12-byte entry is u8 unique ID 0–9, u8 MIDI root 0–127, u16 zero, u32 absolute byte offset and u32 nonzero frame count. Mono PCM16 starts at an even offset after the table. Ranges must fit without overlapping. A file may omit IDs or order them differently.

The export includes `cases/valid.bin` with signed extremes and 21 invalid files. [Vectors](vectors.json) provide expected values and rejection codes. Malformed entry cases have a fresh CRC to test structural checks. Canonical PCM in `pcm/{sd,flash}/` is headerless signed mono little-endian. Each `ID-name.s16le` is the root at 24 kHz. The `-48k` version alternates each sample with the mean of it and the next, rounding toward zero with a zero guard. Velocity fingerprints use truncation of sample × velocity / 127 at 24 kHz. These define isolated input checks, independent of the final mixer.

## Offline evidence

The [browser audition](phrase.js) plays two bars in D minor at 120 BPM. It places each sixteenth exactly 6,000 frames apart, with the same events for both sources. Halo answers only on SD. The browser decodes the shipped images through the C++ reader built for WASM. The mono PCM16 buffers before monitor attenuation are 192,000 frames at 48 kHz, peak 19,322, with CRC32 `6117bb04` for SD and `284622f2` for flash. This short comparison is independent of the team's eight-bar rehearsal.

Native and WASM decoding matched all 19 sample payloads. The native run also checked all 19 doubled-rate references, 1,024 Live kit/key pairs, 32 pad strengths on each bank and all 64,648 possible short lengths of the SD image. Both readers rejected all 21 malformed files. WASM reproduced 76 velocity CRCs. At 32, 64, 96 and 127 the kick peaks at 2,967, 5,934, 8,901 and 11,776 on both banks. The Cortex-M33 example object measured 16,764 bytes of text including the flash image, zero data and 240 B BSS for two views. The SD arena is extra. Full firmware fit, real card timing, physical input and speaker output remain unmeasured here.
