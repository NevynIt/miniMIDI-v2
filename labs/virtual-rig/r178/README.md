# Crossing 1.5 portable player

This is the common R178 component for R180–184. Start in the extracted R178 directory. Use a disposable working copy for regeneration. No server, speaker, network or device is needed.

- Verify with `sha256sum --quiet -c SHA256SUMS` before running. Run `bash verify.sh` with Linux x86-64, Python 3, Node 22 and Playwright 1.51 with local Chromium. This rewrites only generated test files. See results.txt for the latest exchange and test run and regeneration.txt for the earlier clean host run.
- Rebuild using `bash regenerate.sh`. Also needs bash, patch, GCC 12 C++20, JDK 17 (set JAVA_HOME), Emscripten (set EMXX or use /opt/emsdk/upstream/emscripten/em++) and arm-none-eabi-g++ 12. Set NODE_PATH for esbuild if needed. No Android signing or SDK build. The laboratory checkout recipe is `bash r178/export.sh /absolute/fresh/directory` from labs/virtual-rig using the shared R161/R164 and R179 inputs. Regeneration inside the export uses its own android/deps. Run the Android host probes before adapting the runtime. Rebuilding the original Android tree runs its own generator and overwrites android/out/runtime.
- For C++ compile runtime/*.cpp, runtime/vendor/r159/engine.cpp, runtime/vendor/r160/src/*.cpp and control.cpp with C++20 and include paths runtime and runtime/vendor/r160. Keep the same flags in every translation unit. Include control.hpp. Define CROSSING_SMALL everywhere for the compact profile. Omit control.cpp when using mm164::Player directly. Link replay.cpp only in full test hosts. The replay has separate large observation buffers. Use the build.sh recipe, not the inherited Android dependency CMake files alone.
- Linux player.so and Emscripten player.js + player.wasm expose the same serialized calls. In JS use `const x=await require('./player.js')()` or the classic script factory `await Crossing()`. Prefix calls with an underscore. See test.cjs and native.py. Reacquire heap views after calls that may grow memory.

## Play and exchange

Use one owner per instance. Verify the SHA-256 manifest before using banks. For the memory adapter call buffer(length), copy bytes, then install(0) for pack/Pocket.pcm and install(1) for pack/GM/TimGM6mb.sf2 before opening the first song. Copy pack/Crossing.mmp the same way and call loadProject(). Check every result. A bad project leaves the old deck intact. For an external source see pack.cpp. Keep the medium and callbacks live until retirement.

Call cmd(0,1,0,0) to enable digital processing. cmd(12,1,60,101) starts C4 on slot 1. Use velocity 0 to release. Each render() returns a borrowed block of 480 stereo signed 16-bit frames at 48 kHz. A host should start silent, gate output on local consent and discard queued samples on mute or Panic. mute(1) zeros the monitor while processing continues. cmd(0,0) tears down playing state. cmd(1) is Panic and cmd(2) resumes. Stop the score with cmd(3,0) and tape with cmd(5,0). Replacing a song is separate. Screen navigation never requires opening another player.

| cmd operation | Remaining arguments and meaning |
|---|---|
| 101–106 | MIDI status and two data bytes. Channel keyboard and System, A keys, A panel, P85, B keys, B panel. Use 20 with role and USB flag to retire and rebind. |
| 3, 6, 25 | Play flag, seek zero-based step, toggle overdub of zero-based part respectively. |
| 4, 5, 7, 8, 9 | Sample mask, tape playback flag, record duration in seconds, overdub on next wrap, undo. |
| 10 | Slot 1–16, program, single selection flag. −2 unload, −1 activate, 0–6 stock, 8–15 Pocket, 16–143 GM, 144–151 kits. |
| 13, 17, 19 | Piano note and velocity, then profile count/pedals/split, or panel 0/1 and page number. |
| 21–24 | Input and output masks, Thru, audio route gain. See control.cpp for argument checks. |
| 28, 29 | Strip, value and mute flag, or APC copy/paste selector on a Steps or Scenes page. |
| 30–32 | Drum bank 0–7, mixed instruments for a newly chosen arrangement, pad 0–63 and trim 0–100. |
| 33–35 | Focus part and scene, packed order and length, or scene and steps. Scene A is 0. First entry occupies low three bits. AEA is (32,3), AAEEA is (2304,5). |

view(int[352],byte[293],panel) reads applied state, 55 USB-MIDI lamp packets and 73 key-guide bytes. Indices 256–271 hold programs, 344–345 chain count and order, 346–350 lengths, 351 playing scene. drain returns packed MIDI words. The pinned Android player.js and Manual.html document the original controls. Device trims and identity preferences belong to the host. Save via storeProject() and copy its returned length from projectData(). Use a separate verified candidate and durable replace for last-song recovery. Never overwrite an original asset. Only committed takes are recoverable. Keep boot selection independent.

## Bounded media and measured limits

- crossing::install(gm,Media) accepts a byte range reader. It checks bounds, not bank identity. Failed PCM reads return zero and set crossing::fault. Check it each block and rebind on a valid medium. The indexed TimGM bank must match exactly. Pocket consists of 72 little-endian count-prefixed PCM16 clips. Stock Kit retains the original synthesized reference path when the Pocket bank is absent. Mount both for 1.5. Run the original replay before mounting either.
- crossing::mount(mm161::Source,mm160::Store) opens an immutable project with epoch checks. crossing::commit(mm161::Sink) returns the length for the host to finalize. Supply 2,048-byte pages with distinct take IDs and truthful sync. The pinned R179 medium.hpp and CROSS15.BIN provide the cached read example. The example uses a read-only file. small.cpp tests separate temporary page storage, print, overdub and failed write. A synchronous callback is not a hardware timing guarantee.
- Full player 2,045,192 bytes on Linux, 65,535 rows, 255 passes, heap-grown voices, pages and queues. WASM starts at 64 MiB with growth. Full memory file swaps can hold two decks and additional project copies. Memory exhaustion is not a recoverable admission signal.
- Compact Linux model 80,120 bytes per Player plus dynamic allocations. 192 rows, 16 passes, 32 sequence tails and voices, 12 rack voices including GM layers, 20 patch generations, four overlapping stream hits, 128 outgoing messages. R179 medium 7,584 bytes. Use external file APIs on small systems. A transactional swap temporarily needs two decks. The optional direct Player interface lets a target control lifetime. Do not equate sizeof with peak RAM. No allocator ceiling or real-time assurance. Cortex-M33 soft-float relocatable object measured 254,617 text, 8 data and 3,970 BSS bytes before final link, libraries, stack and heap. No board execution.

## Evidence and provenance

Requirements miniMIDI-v2 5229c4c, Android labs/android 121a2e1a6ea77d1d3e49c4926d4a2a26d7cf8838. See android-delta.txt for all paths since R170 a3b9f7e. R172 separated monitoring and session lifetime. R173 added Pocket, dynamic voices and long takes. R174 brought trim, APC Files and touch. R175 added balance and TimGM. R176 added recovery, mixed picks and scene order. extract.py runs after Android mobile-runtime.py, preserving the R164 1b2d4337 dependency, commands and view projection. Only storage, target limits and host plumbing change. Baseline dependency history and licenses are in android/inputs.sh, android/inputs.sha256 and runtime/vendor. The R179 adapter and image are pinned by SHA256SUMS. TimGM6mb is separate GPL-2 content. Its original editable SF2, attribution and license are in pack/GM. Keep those, the original Pocket samples, source, generators, GPL text and all vendor notices with redistribution.

| Shared checks | Software evidence |
|---|---|
| 1–2 | Original JNI probes and native/WASM replay. Muted WASM accepted MIDI and mix edits during playback. Both profiles rendered 136 GM choices. Pinned Java probes covered 64 drum attacks, trim, 16 parts and 64 voices. |
| 3 | Four-row and 32-step follow, wrap, jump and held edit in replay. A–E lengths 1–32, eight entries, AEA transition and AAEEA restart. Chromium exercised real WASM actions and lamps with the Android touch fixture. |
| 4–5 | Oracle compares 59 ordered deliveries and 400,000 stereo PCM16LE frames exactly against Android host output at block sizes 480 and 127. The full profile admits the extra part. Compact refused voice 13 without losing 12, recovered via Panic, reported a bank fault and retained the previous take after failed overdub. |
| 6 | Android JNI generation 3 → WASM Hybrid → Android JNI stopped, nine events and both takes. WASM AAEEA Violin → Android JNI Viola → native stopped and playable. Missing Dusk and boot choice checked in replay. |

The JNI oracle uses the pinned native Android code on Linux. No APK, device, service or physical output ran here. Chromium exercised the original gesture test with a test-only WASM CSP allowance. File picker and service calls were mocked. Fullscreen, actual autosave scheduling, macros, label and dial fidelity, device recovery, platform import dialogs, USB and sustained timing still require target checks. The Android import and lifecycle sources remain available separately. No replacement target package is implied.
