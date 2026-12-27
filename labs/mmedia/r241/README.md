# R241 • FW-L07 v1 • Offline media preparation

Can a foreground importer supply prepared R12 assets, R230 PCM views and R204 messages without parsing in playback? The native and Node WASM fixture runs agree byte for byte. This is offline work only. No PB, RR or deadline-qualified callable is registered.

[Open Media inspector on Labs](https://ai.dweomyr.it/minimidi/mmedia/assets/media241.html) or open media241.html in the handoff. Select Tempo change, inspect event 4, switch to 44100 Hz and inspect the same tick. The last event moves from frame 48000 to 44100. Try Stereo PCM24 and Broken track. The live browser decoder accepts local WAV and MIDI up to 1 MiB. The selector below it explores recorded native acceptance rows including SF2 and loose DS. Silent infrastructure test, no audio or MIDI permissions. Muted Chromium exercised the live origin through mMedia's home link, malformed recovery, local input, trace controls and keyboard return. External HTTPS redirects anonymous clients to sign-in. No authenticated edge or device claim.

## Import for FW-L05 / R263

Take media.hpp and media.cpp from labs/mmedia/r241 with the staged inputs/ include directory. Build C++17 little-endian with -DR134_SMALL -DR14 -DR12_PAGES=8 consistently. For consumption of views compile pcm.c and ratio.c as C11 once with the same includes. Use test.cpp as an independent caller. No VM, mixer or rack needed. ABI v1 pins follow plan 603a5a2, architecture 3a51b72.

- instrument(reader, io, path, ordinal, generation, candidate) reuses R134. Supply a valid NUL-terminated relative path, immutable files, nonzero generation and a fresh inactive Selection. Its IO callbacks here are a memory-backed filesystem double. SF2 preset ordinal or loose .dspreset with relative WAV files only. R134_SMALL limits to 24 files, 32 regions, 4608 image bytes. Reject warnings except the declared precision reduction. Inspect warnings and publish only ready, sealed images. A full CRC audit can read entire sources. Keep originals and verify generations before publication. No file lookup in PB. Never serialize host pointers.
- prepared/sound.mmi (119 bytes) and wood.mmi (150) are sealed MMI1 images for the generated Wood preset at root 60. Use prepared/ as the mount root including Light.sf2, Wood.dspreset and Waves/Wood.wav. The fixture maps this last name to flat Wood.wav in scratch. MMI1 retains file references, ranges and CRCs. Identity selection, stale live leases and switching remain downstream.
- wave({data,size},asset) borrows the exact payload. Keep input alive and stable. RIFF little-endian, 16-byte PCM fmt, one data chunk, mono/stereo signed 16 or 24, 1–192000 Hz. Reject other chunks. writeWave makes canonical RIFF with even padding. R230 handles conversion and playback separately. Check ratio230 and pb230 admission independently, including ¼–4× rate, addressability and resident span. Four 32-frame test blocks match exact left samples, with no IO calls.
- midi({data,size},rate,score) reads SMF0 PPQN, running status, channel messages, tempo changes and mandatory end marker. Format 1/2, SMPTE, SysEx and other meta events are unsupported. Maximum 256 entries including tempos, final tick 16777215, 1–192000 Hz. Stable source order, default 500000 µs per quarter. Frames are floor of integrated tempo at the requested rate. Nonzero tempo identifies timing entries, never route them as MIDI. Use frame order for subsequent scheduling. writeMidi serializes ticks with explicit statuses and canonical deltas. Preserve original bytes separately. Fresh disjoint output buffers only. Failed writes set used to zero. Discard failed candidates.
- Score, Asset and Selection are process-local. Only MMI1 and the file codecs are interchange bytes. No change to R161 project persistence, R179 streaming, R187 Pack preservation or R202 local selection.

## Repeat acceptance

From /mnt/data/Firmware/R241 on Linux with GCC 12, Node 22 and Emscripten available via PATH or /opt/emsdk

```sh
sha256sum --quiet -c SHA256SUMS
export WORK=$(mktemp -d)
bash check.sh
bash wasm.sh
```

The checkout version verifies R204 1ce55d19, R230 6cad0aa5 and transitive R207 86442b88 and R208 e559e604 via pins.txt. R12 headers 7abeff13487f and mMedia R134 sources and original signals at 9532942c3dc5. The handoff includes these inputs and producer notices. Generated probe.js is the same WASM probe, golden MIDI, PCM and trace embedded by the Labs build. Run browser.mjs with the origin root URL and WORK as arguments from the lab with Playwright and optional CHROME path.

See native.txt, staged.txt, wasm.txt, browser.txt, prepared/trace.csv and golden.txt. ASan/UBSan, truncated inputs, unsupported variants, missing sample, capacity refusal, exact 256/257 boundary, same-tick order, timing, odd padding and canonical save/reopen. The truncated SF2/XML fixtures exercise short headers, not exhaustive malformed-file coverage. No general SMF, SoundFont modulation or custom XML effects guarantee.

GCC x86-64 -Os provider object text/data/BSS 23196/336/0 bytes including R134 header code. Largest individual reported stack frame 2976 bytes for writeMidi, not transitive closure. Reader 12304, Selection 5928, Score 6168, Asset 32 bytes (24 WASM). No explicit heap in the new provider. Host harness, filesystem, libc and browser storage are additional. See objects.txt and stack.txt. No hardware, cross-target resource or timing qualification. Replay shared sample import, capacity refusal, event order and exchange on each consumer before deployment.
