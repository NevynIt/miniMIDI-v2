# R213 · One native instrument, two targets

Can one package carry both Arm variants without fixing arena sizes? Yes for these reviewed objects. [Inspect the hosted trace](https://ai.dweomyr.it/minimidi/dsp-vm/pulse213.html). Select an object, drag across frame 64 and replay the WASM source. Silent infrastructure test.

## FW-T02-LINK handoff

Import **r213/pulse.json**. Check SHA-256 against evidence.txt. Select the exact CPU, ISA, Thumb LE AAPCS32 soft calling convention, FW v1 and offline REL model. No pool size or address dependency. Each variant contains the voice and a separate required envelope provider R35/1.

- Sections give bytes, alignment, ELF flags (1 writable, 2 allocated, 4 executable) and hex payload. Null means zero initialize. Copy initialized step. Exports give section-relative byte offsets with Thumb tag removed. Restore tag for function pointers.
- Resolve section symbols and stop213 locally. Bind envelope to the matching .entry.amp. Sites are byte offsets. REL addends remain encoded, use decoded value only once. ABS32 addend zero, Thumb BL addend -4. Check reach and alignment before encoding. Finish code bindings before making immutable. No relocation-free XIP claim.
- Call init213 with aligned Voice213 state, then pulse213 with R204 fw_block, then stop213. Returns 32 or 0 on invalid window. PCM int32 in state. One fixed 128-sample period oscillator. Last gate wins, up to four commands at block start because fw_block lacks offsets. One dry loop of 32 and one synchronous envelope loop of 32. Only env, held and sum fields of borrowed Block35 are defined for that provider. No queues, heap or retained pointers. Single serial instance due to shared counter and step.
- SRAM before padding includes voice text 268/264 B and envelope 70/64 B (M0+/M33), 16 B wave, 4 B initialized and 4 B zero storage, 140 B caller state. GCC stack estimates 144 B PB plus 20/16 B callee, init 8 and stop 0. Budget alignment, caller, interrupts, events and stubs separately. Require complete SRAM placement proof later. No Arm execution, timing, clock qualification or WCET. Strict use unqualified.

## Replay

From r213 run bash build.sh with Arm GNU 12.2.1, GNU readelf, host C/C++17, Python 3, Emscripten and Node. R204 defaults to /mnt/data/Firmware/R204. Verified Probe Hub 1ce55d19b1374744b0a157f0f4a245b5cda60c47 runner and headers. R35 envelope and ABI from DSP 9532942c3dc53af1ca92be8706f7b59126334baf. Plan 603a5a2, architecture 3a51b72. No E08 dependency. Flags in build.sh. The packer accepts only reviewed objects pinned by approved.json. New compiler outputs require fresh review. This is no general ELF parser or authenticity guarantee.

Four 48 kHz blocks, gate on at 0 and off at 64. R204 RR and Callable observation doubles. Real dependency inside PB. Independent golden.txt matches host and two WASM runs. Four events, overflow, wrong frames, lifecycle silence and six bad objects tested. Rebuild checks pinned JSON. Run node browser.cjs http://CONTAINER_IP:8101 with Playwright for muted hosted checks at 360 and 1280. Only DSP lab surface changed. Future consuming targets replay shared checks 2, 4 and 5 for notes, rendering and recovery.
