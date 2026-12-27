# R232 · FW-P21 stereo tape v1

[Keep the groove](https://ai.dweomyr.it/minimidi/sequencer/sram/index.html) under Sequencer → Demos → SRAM tape. Play the band, add Felt and Glass, undo Glass, then try it again at half feedback. Drop the next input halfway through a pass to hear the retained take on Play. The staged index.html also works offline.

**Question.** Can a bounded processor capture a rendered stereo phrase, free its sources, replay, overdub and undo without storage service? Yes. The provider performs no I/O, allocation, synchronization or whole-loop copy during playback. Its only external block calls resolve existing memory leases. Disk-backed operation belongs to P24.

## Import

Use the producing commit in REVISION, branch labs/sequencer, labs/sequencer/r232. MIT. Compile tape.c as C11, include tape.h from C or C++. Supply R204/include (1ce55d19), R206 (f5dd8a61) and R207 (86442b88). Link memory.c. The scheduler owns clock.c and supplies the same accepted frame_tick to all clients. Import no demo arrays or R141 player. See fixture.c for a complete host caller.

1. Initialize an exclusive mm_arena once. Before playback call p21_init with the first tick and desired length in frames, then pass that same tick to p21_block. Supports 32–192000 frames, including a partial final cell. Setup reserves and zeros all three banks. Insufficient capacity leaves the arena untouched. Retire users before resetting or reusing storage.
2. Advance ports to absolute block first/32. Acquire current-block leases on distinct tracks for left and right input and output. Call p21_block once. Release readers and publish writers even on failure. No pointer retention. Use both inputs NULL for source-free replay. During playback supplied dry input is monitored once over the loop. Never feed a monitored sum back as dry input. Stopped output is zero.
3. One optional command at block entry. CAPTURE on an empty deck records one loop. PLAY restarts a stopped take at zero. DUB arms one loop at the next head zero, including the current sample if already there. UNDO switches to the single parent before emitting head zero and consumes the undo. While stopped it switches without starting. STOP cancels queued or unfinished work immediately and rewinds without clearing committed takes. NONE advances only. No unrequested fade, quantization or resampling.
4. Each printed sample is signed 16-bit saturating dry plus old × feedback / 10000, truncating the old contribution toward zero. Feedback spans 0–10000. Count clipped channel samples per printed take. On completing the last sample swap bank indices. The next frame replays the new take even within a block. Three banks protect the previous undo during interrupted work. IDs increase on print attempts and can have gaps.
5. p21_current returns NULL before commit. Otherwise the borrowed take includes ID, epoch, first recorded absolute frame, rate, length, clips and planar cells. Read frame i as left[i/32].pcm[i%32] and likewise right. Ignore padding. Single owner only. Borrow ends before the next block. Snapshot or transfer ownership outside this provider for longer use. Caller handles persistence, not the audio job.

**Failure contract.** P21_STARVED consumes the block. Missing both inputs during printing aborts at the first required frame, zeros the remaining output, stops and preserves current and parent. PLAY restarts immediately on the next tick. A valid resident take has no read queue to drain. Empty PLAY returns P21_EMPTY. All other refusals leave output and cursor untouched. Reject half-connected or stale leases, repeated ticks, epoch/rate changes, conflicting operations, invalid feedback and exhausted IDs. Correct the request and retry the same tick before advancing. Scheduler handles missing output or lost clock separately.

## Replay and evidence

Run **bash check.sh** from the round directory with GCC, Node, Arm GNU and wasm32 Clang. FIRMWARE defaults to /mnt/data/Firmware. Inputs are SHA-pinned producer manifests and the existing synthetic R141 reel.js (staged with the test or in build/r141). No external media. See evidence.txt for exact hashes, sanitizer and muted browser results. Source baseline e9dde3e, architecture 3a51b72 and plan 603a5a2.

| R141 stereo reference | Active ID | Capture frame | PCM CRC32 |
|---|---:|---:|---|
| Drums and bass | 1 | 0 | 4c869cdf |
| Add Felt | 2 | 384000 | 03eae81d |
| Add Glass | 3 | 768000 | 066690ef |
| Undo | 2 | 384000 | 03eae81d |
| Half of Felt mix + Glass | 4 | 1536000 | 3a831b74 |

R141 Tape relay (1904ff00) supplies dry inputs and independent replay buffers from R25 keys and R68 drums. R15 (696b6bee) and R160 (3f6a8b28) supply the recording arithmetic and parent semantics. Native and WASM check every sample of each print or undo and the following no-input turn. The native test also checks the borrowed cells. Separate 45-frame case queues at 64, prints at 90, undoes at 180 and loses input at 225. Tests include signed clipping, cancellation, retry, quota, 44.1 kHz and low-word rollover. Shared check 4 covers source-free render and overdub across host/browser and future RP integrations.

From labs/sequencer refresh with the existing desk engine after check.sh. The server serves dist on 0.0.0.0:8110 behind Access.

    python3 r232/publish.py && python3 tools/web.py
    cd r232
    /opt/browser-venv/bin/python browser.py http://$(hostname -I | awk '{print $1}'):8110

The page renders the input layers ahead of listening. Each action computes a pass and source-free replay in WASM. The browser monitor starts from frame zero on changes. After simulated starvation the page precomputes a recovered PLAY pass with the monitor stopped. The trace measures simulated audio frames, not browser wall time.

## SRAM and qualification

Banks consume 6 × ceil(frames/32) × 64 bytes. At 48 kHz, ¼ second uses 144000 bytes, ½ second uses 288000, and four seconds uses 2304000. The latter is a host fixture. No full RP memory fit claimed. Add state (176 bytes on both Arm builds), external tracks and caller storage. The host fixture reserves its maximum pool for all sizes. The page reports the selected bank requirement.

One job per 32 frames, stereo, up to 64 mixes, one command, one queued action, at most one wrap, at most three candidate indices inspected. No heap, voices or disk queue. Thumb GCC -Os soft-float M0+/M33 objects use 1352/1252 bytes text and zero static data/BSS. Linked footprints including helpers 1920/1348 bytes. Own block stack 112/96 bytes. Place state, banks, track data, stack, code and helpers including signed division in SRAM. Preflight R207 access and publication outside the block. These links establish sizes only. No inclusive runtime stack, measured cycles, emulator counts, CPU frequency, bus/IRQ/DMA interference bound, physical playback or WCET qualification.
