# R17 · Glass to Wire

[Play the Studio demo](https://ai.dweomyr.it/minimidi/dsp-vm/native.html) · [Integration handoff](HANDOFF.md) · [Physical takes](results/bench.csv) · [Recovery log](results/handback.txt)

**Listen → Load B → Swap to Wire → Back to Glass.** Hold a chord with A S D F. Move Wire bite from 0 to 127. The FM spectrum opens up while the two oscillator phases, note identity and envelope continue. Try an M0+ file while the good voice is still staged.

**Recommendation** — stage one position-independent 32-frame voice at a time in internal SRAM. Leave notes, control mapping, time and the mix with the host. Publish at a block boundary. Keep one previous slot for rollback. Budget the load separately from the pointer change.

## What ran where

| Place | Work |
|---|---|
| Isolated RP2350, 150 MHz, one Arm M33 | Real code copied from a simulated card to executable SRAM. A RAM-only CDC harness clocks the R16 solo job and measures deadlines. All audio stayed digital. |
| Unified Studio | R08 with R18 edits and R17 in one RP2350 Arm ELF. Desktop and WASM replayed all six covers. The page uses that Studio WASM worker and C++ equivalents of the guest entry points. |
| Card timing model | R13 read times from a different RP2040 plus measured R17 staging. Real card service, bus contention, PSRAM, the complete Studio on hardware and acoustic output remain unmeasured here. |

## Physical comparison

Fixed16, 48 kHz, 32 frames, 30 voices, 3,300 jobs per complete take. Each job has 666.67 µs. Times below are µs. R16 is the [earlier static run](../r16/HANDOFF.md) at the same clock. R17 uses the same score, staging ring, mixer, capture and deadline rule. The firmware layout and dispatch differ. The measurements compare whole implementations, so the 26 µs lower peak for Glass cannot be attributed to loading itself.

| Voice | Synthesis peak | Job p99 | Job peak | Whole-score hash |
|---|---:|---:|---:|---|
| R16 statically linked | 432 | 474 | 508 | f48792b7 |
| Glass, fixed A | 408 | 453 | 482 | f48792b7 |
| Wire, relocated B, bite 0 | 429 | 472 | 507 | f48792b7 |
| Wire, position independent at A or B, bite 0 | 416 | 459 | 494 | f48792b7 |
| Four swaps, bite 0 | 427 | 472 | 561 | f48792b7 |
| Four swaps, bite 96 | 427 | 472 | 561 | 9032eb81 |

29 runs covered 89,643 jobs. All 2,311,776 captured signed samples matched the desktop reference, including overload prefixes. Capture begins at frame 19,200 after the silent lead. The hash includes the lead. A missed simulated delivery can still have a correct computed sample. R17 logged 1,488 bytes of peak stack use in the measured section.

| Voices during swaps | Peak job | Jobs over 666 µs | Late deliveries | Jobs completed |
|---:|---:|---:|---:|---:|
| 30 | 561 | 0 | 0 | 3,300 |
| 36 | 643 | 0 | 0 | 3,300 |
| 39 | 685 | 1 | 0 | 3,300 |
| 42 | 726 | 2 | 0 | 3,300 |
| 45 | 767 | 173 | 150 | 1,372 |
| 48 | 805 | 119 | 99 | 1,219 |

36 was the highest tested swap count within every single block budget. 42 still delivered through the ring. At 45 a fixed voice alone finished, while swapping overran. The last two swap runs stopped early, so their counts cover different prefixes. For a new mix leave room beyond the 24 µs remaining at 36 voices.

**Staging** cost 112–114 µs before playback and up to 122 µs in the running job. This includes the simulated page copy, checks and installation. The slot changes read as zero at 1 µs resolution. The simulator sent the card over CDC before the clock started. It supplies four 512-byte sectors per file, with no filesystem or physical SD traffic.

**When to ask** — [replaying 10,240 R13 page times](results/readiness.csv) with 122 µs added to each leaves 14 reads late with two blocks of warning. The maximum combined time was 7,159 µs. Eleven blocks covered these observations. The live test requested 12 blocks ahead. For an unpredictable key, keep the current voice ready and defer changing the sound to a fresh cue if the file is late.

## Inside the files

[Build flags](modules.sh) · [ABI](abi.hpp) · [Entry](voice.cpp) · [ELF inspection](pack.py) · [Manifest](results/modules.csv) · [Loader](loader.hpp)

GNU Arm 12.2.1, SDK 2.1.1, RP2350 secure Arm profile, little-endian Thumb, Armv8-M Mainline with DSP and single precision hardware, EABI5 base calling convention, softfp, CMSE. All accepted voices use 32-bit phase, Fixed16 and rounded Q15 interpolation. The packer inspects the actual CPU and ABI attributes, entry, unresolved symbols, calls and relocation records. It rejects unexpected dependencies. No writable static data, constructors, GOT, C library or compiler helper imports are needed.

| File | Code and literals | Read-only table | What changes on load |
|---|---:|---:|---|
| Glass | 248 B | 1,024 B | Fixed slot A. ABS32 at +0xf0. |
| Wire | 284 B | 1,024 B | ABS32 at +0x114 changes from 0x2007d11c to 0x2007d91c in B. |
| Wire PIC (mist) | 280 B | 1,024 B | Internal REL32 at +0x110. The linked bytes work in either slot. |

A 64-byte NVI1 header carries board, ISA, calling convention, context and host versions, helper requirements, file ID, base, mode, size, table boundary, relocation location, Thumb entry and checksum. The host gives the module a 24-byte context and a 12-byte versioned helper table. Wire calls one helper through that table per voice block. It restores the input gain before returning. Both versions use the FM code extracted from [the DSP kernel](../src/native.cpp). The packaged modules live separately from sound libraries.

## Failure and recovery

**Native modules have firmware privileges.** A header and checksum help catch mistakes. They provide no execution isolation. The RAM trial starts with an empty card, accepts only six approved test pages with pinned SHA-256 digests and seals it before use. Studio accepts only its five built-in fixtures. A general third-party native loader would need a separate trust decision.

- The board rejected an incorrect page before mount. During playback the M0+ and M33 hard-float binaries, short read, wrong fixed slot, active overwrite and damaged payload left Glass unchanged. A late file missed its cue and stayed staged. Desktop tests flipped one byte at every page position and rejected bad versions, imports, bounds, pointers and unapproved rechecksummed code.
- A RAM trial first proved serial BOOTSEL and returned to verified ROM without a client in 11.326 s. A deliberately infinite guest later stopped the main loop. The early R33 watchdog returned to verified ROM in 10.627 s including enumeration. Recovery interrupts the music. No guest restarts on boot. A guest that deliberately disables recovery is outside this test.
- The operator verified the installed digest, restarted silent CDC, reloaded a clean card into a fresh trial and repeated both 30-voice renders. A final serial BOOTSEL round trip confirmed the same UID and idle R33 after 11 s. Port 3-3 was released at 12:03:04 UTC on 20 December 2026. No flash writes, real media, other devices, playback or microphones. See [R33 recovery](../r33/RECOVERY.md).

## Reproduce offline

From `labs/dsp-vm` with the lab toolchain and local Git objects for R08 `68a258cb8d29` and R13 `f1aa73505295` available, run

```sh
bash r17/check.sh
bash tools/web.sh
url="http://$(hostname -I | cut -d' ' -f1):8101/"
node r17/browser.cjs "$url"
node tests/demos.cjs "$url"
```

The browser commands expect the [normal lab server](../README.md#run) and Playwright. They mute physical output. The site rebuild uses the five trimmed, digest-checked pages in [demo.hex](results/demo.hex) and needs no Arm compiler. The offline checks rebuild the Arm trial, inspect guest ELFs, regenerate the combined Studio, exercise its MIDI and mixer path, run sanitizers and validate [recorded timings](results/timing.bin.gz) and captured PCM hashes. The timing file concatenates runs in CSV order, five little-endian uint16 µs fields per slot for work, lag, synthesis, mixing and control. The historical [device harness](session.py) has no hardware action by default. Its assignment has ended.
