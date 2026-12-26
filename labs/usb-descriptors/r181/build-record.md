# Crossing 1.5 · Studio · 24 December 2026

Previous Studio release R168. Target source `labs/usb-descriptors` at 1dc08a41cdc6d61ccc80246c7dd105c9b5335a2a. See REVISION for the handoff commit, [recipe and pins](README.md), shared requirements 5229c4c and Android 121a2e1. Inputs are R178 actions.inc and pack/Crossing.mmp, SHA-256 bad10d9bb40924064e549c820bcb7d11bc68f188f03d087fde542f09273acc57. No automatic migration to or from .MMS. Preserve original media and open a copy.

| Target | Artifact, checksum and recipe | Environment and evidence | 1 Start | 2 Play | 3 Follow | 4 Render | 5 Recover | 6 Exchange |
|---|---|---|---|---|---|---|---|---|
| miniMIDI Studio | Studio.html · [hashes](evidence/files.txt) · [build](README.md) | [WASM and Android JNI](evidence/core.txt), [offline Chromium and simulated ports](evidence/browser.txt) | Pass | Pass | Pass | Pass | Pass | Pass |
| Studio physical connections | Same client | No physical access | Untested | Untested | Untested | Untested | Untested | Untested |

Pass refers to the software reference checks. The simulated consoles test the serial adapter separately. No serial board ran the replay. The full Android host probe ran on Linux JNI, without an Android OS, emulator or phone.

* 1 and 5 — Silent output by default. Edit scene lengths, chain, level and preset, then mute and verify zero monitor peak with advancing score. Virtual MIDI assignment, detach, reconnect, 55 feedback packets and Panic. Reload recovered AAEEA, 8 and 16 steps, Violin, mix 85 and local trim 73 stopped. Independent boot survived an external open. Missing Dusk.wav and corrupt input preserved the live project.
* 2 and 3 — Android touch controls in Chromium at 390 × 900. Pointer sweeps on 13 chromatic and 13 P85 keys, chord, backing, APC Files and Grid, labels, fullscreen, macro dial, copy and paste controls, follow at 4/5/8/9/32/1/24/3. The common replay covers split, held edits and manual browsing. Native Android probe covers confirmed paste and mixer. A–E, lengths 1–32, 8-entry chain, AEA transition and invalid bounds verified in WASM.
* 4 — All four arrangements and all 136 GM choices rendered digitally. Pocket PCM and drum-power.csv reproduced byte for byte. JNI measured 64 distinct attacks, trims, 16 parts and 64 simultaneous voices, ten-second take and reopen. Browser tested record, unload, loop, overdub and undo. Exact comparison against Android gold before bank installation, 59 events (708 bytes), 400,000 frames at 48 kHz stereo PCM16 LE (1,600,000 bytes), 505,342-byte After.mmp, zero tolerance before output scheduling.
* 6 — Browser exported AAEEA.mmp with Violin. Pinned Android JNI Exchange reopened it and saved Android.mmp with Viola. The same browser file picker reopened Viola. The Android reference also accepted the WASM Hybrid edit with nine events and parent take. Both simulated R165 and R166 downloads returned the starter intact. [Classic regression](evidence/classic.txt) exercised the earlier worker and X1 peer separately.

## Resources and differences

Studio.html is 22,465,520 bytes. WASM is 324,866 bytes with 64 MiB initial linear memory and growth. Pocket is 9,984,288 bytes and TimGM is 5,969,788 bytes. Project swaps and board validation temporarily require extra memory. Timers service 480 frames every 10 ms. Voice limits, sustained timing and browser memory exhaustion depend on the host. The JNI result is a software observation only.

| Target and check | Player impact | Cause | Workaround | Owner and next verification |
|---|---|---|---|---|
| Studio 1, 5 | Background tabs may stall. Unfinished takes may be lost. | Browser timer and IndexedDB, no Android service | Keep foreground, finish recording, export before closing | USB to verify scheduling and quota on mobile browsers |
| Studio 2, 3 | Pointer gestures tested without physical multitouch. MIDI assignments are session-local. Profile slots retain range, split and pedals only. | Web MIDI and browser storage | Reassign after reconnect, save full project | USB to check hardware pads, feedback and identity |
| Studio 4, 6 | Loose WAV/SF2/Decent Sampler conversion unavailable. Serial remote provides v1 controls and downloads only. | Portable ABI and board protocols | Use prepared MMP and included GM bank. Use Classic for legacy workflows | USB and player owners to verify import and negotiate future 1.5 console support |

Offer Studio, Classic, Guide and source together for offline use. See Guide.html for recovery. No push, device changes or hardware claims.
