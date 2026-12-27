# D05 runtime review · pass 2

**Approve** refinement 9415cceb8a933ab47547b7fe53e781862e72c3ff. Both first reviews trace to c99a2367338d7c401af1c5b62eef34b4a1ceac4d under approved D01 and D04. Both material runtime findings are resolved. The five families retain one new record and no mandatory dispatch or per-event request layer.

## Resolution

* **PCM readiness.** The aligned Page contains 32 live lanes. Compatible direct RX requires verified encoding, layout, visibility and disposable storage. Incompatible input needs 2048 staging bytes and 1024 conversions, reading and writing 2048 bytes each before demand. A short exact read exposes no PCM. After quiescence budget a full clear or stop and re-prime. Keep staging through its last read.
* **Control recovery.** One count covers five normal positions and two reserved releases. Every reader accepts seven. The 88-byte batch rounds to 128 bytes. Charge rejected raw work, five channel checks, up to seven visits per reader and terminal status. Loss before closure follows accepted ties. Loss at closure uses offset zero in the next eligible batch. Budget another live batch if the first remains frozen. Hold the session through bounded shutdown drain.
* **Output and display.** A valid empty batch holds level. Missing output initiates safe idle independently of input drain. The frame-33 irrevocable edge requires final confirmed idle afterwards. Reject the illustrative frame-34 deadline without a proven bound. Separate read and paint ticket types preserve queue pairing. Serialize overlapping sink effects through completion. The 3392-byte parent span sends only 256 bytes via eight rows or packing. Repaint current content after quiescence.

## Work and deadlines

The read trace needs one grant, a separate busy probe and two observations. Charge descriptor setup, result copies, barriers, coherence, chain and error IRQ counts, nested stack, deferred service, collection gaps and bus interference. A 512-beat transfer gives no interrupt bound. D01 orders ready publication and reverse retirement. Drain chained access and late interrupts before reuse. No PB polling. Keep reachable PB helpers, stack, working ranges and fallback lanes in internal SRAM.

Two pages occupy 4096 bytes but provide only 32 ready mono blocks during refill. The R279 stress gap consumes 58.668 blocks at 48 kHz, requiring 59 before margins. This comparison supplies no provider deadline. Prove repeated refill and return of the old page, FIFO cutoff and drift separately. Bound D02 packet parsing and releases independently of storage.

## Checks and Circuit replay

Unchanged v2 examples with pinned D01, D04 and transitive D02 passed C++17 syntax and assertions on GCC 12.2, Clang 14 and Arm GNU 12.2.1 for M0+ and M33 Thumb with -Wall -Wextra -Werror -fsyntax-only. Independent host arithmetic confirmed FE FF decodes to −2 little-endian and −257 big-endian, the stress gap above and frame 7000 at block 218 offset 24.

Tracks and Rhythm require 24 outgoing frames then eight replacement or silent frames. Keep known absence distinct from failed preparation and late delivery. Admit simultaneous typed fills through 31/32 including decode, tails, release and choke bursts, or serialize with proven lead or reject. V08 should compare PC/WASM cuts, held B, stale releases, polyphony, seeded transitions and automation under local and lead-compensated remote schedules. Preserve unknown bytes and originals on cancelled export.

Carry direct and staged reads, removal, independent audio/MIDI, display overlap, control loss across closure and idle confirmation into V04/V07 replay on applicable Linux/Pi, browser/WASM, RP2040 and RP2350 Arm/Hazard3 profiles. No driver execution, target SRAM fit or physical timing qualification.
