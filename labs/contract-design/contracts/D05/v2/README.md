# D05 · HAL, DMA and asynchronous operations · refinement

[Header](contract.hpp) · [Examples](examples.cpp) · [Evidence and alternatives](../v1/analysis.md) · [Review decisions](responses.md)

Required inputs are [D01](../../D01/final/contract.hpp) at 52edc411c59def4a91b763007897953d77e2560d and [D04](../../D04/final/contract.hpp) at cbd4b3b67ae3bc0db20ff60829594bb924eb77c0. [D02](../../D02/final/contract.hpp) at 1a80c02b69613bf41a805a4de5fdd9778e3bf30b supplies the existing communications format through D04’s ancestry. No changes to approved contracts.

Five families share memory and ownership rules. Only Control needs a new public record. The selected binding supplies applicable endpoint, session, direction, format, clock and resource facts once. A maintenance barrier needs no periodic clock. HAL owns physical adaptation. A composite device may expose several independent endpoints.

```text
Core 0 service      submit → device / DMA → IRQ → validate → collect
                         exclusive inactive SRAM             ↓
Core 1 PB           render ready A → render A → acquire ready B at cutoff
Display service     submit tile → independent completion and retirement
```

## Storage · 2 KiB exact read

Example assumptions are one 48 kHz mono stream, two disjoint aligned 2048-byte SRAM buffers and one request cell. A contains ready audio. B is disposable. Core 0 owns submission, collection and device service. Core 1 reads only published PCM. The plan reserves the board’s bus, transfer channel set, pacing source, interrupt lane, priority and staging independently of audio service. Actual IDs are deployment facts.

The pinned object holds packed mono signed two’s-complement PCM16, little-endian, in chronological order. Each direct page is a live 64-byte-aligned array wrapper containing 32 mono lanes. Admit a representation write only with matching native layout, alignment, coherent isolation and DMA reachability. Bytes FE FF mean −2. Opposite native order would give −257. On mismatch use separate byte staging, decode 1024 samples into live typed storage and retire staging after the last read. Charge 2048 extra bytes plus 2048 bytes read and 2048 written before block 32. Never cast a byte page to lanes.

1. At block 0 request bytes [4096,6144) from a pinned 8192-byte object. Check offset ≤ size and length ≤ size − offset, destination extent, permissions, granularity and coherent isolation. For a 512-byte logical sector this spans sectors 8–11. Reserve completion capacity. One pending return grants B. A second request against the full queue returns busy without taking its buffer. Retry only on a later admitted turn.
2. HAL acquires the descriptor and starts one range. A 32-bit transfer engine could use 512 beats on an eligible path. Hardware needing several segments uses a bounded prepared chain or explicitly budgeted service. No application turn per 64 bytes. PB continues from A. At block 4 a single observation may still return pending.
3. On the compatible direct path suppose the device finishes by block 12. The IRQ records completion and defers bounded work. HAL confirms final peripheral status, last DMA access, exact extent and required synchronization before publishing a terminal result. At block 13 the matching collect returns done with 2048 bytes. The device loan ends. Check session, asset revision and target interval, then publish B with release ordering. PB acquires it for block 32. Keep A pinned until every reader returns ownership. Reading storage early never advances the audio clock.
4. Alternative trace: removal after 512 bytes. Invalidate admission and suppress delivery. Keep B inaccessible even if a timeout fires. After confirmed quiescence collect failed with removal reason and 512 bytes of progress, zero usable bytes. Restore empty before reuse or stop and re-prime. Drain old session 7 even after invalidation. Its ticket cannot retire session 8. Without a retirement proof quarantine B and fault conflicting work. A late successful completion after cancellation must also drain once without starting stale audio.

Quiesce chained transfers and late IRQs before reuse. Budget a 2048-byte clear on failure or stop and re-prime. Store and Screen use distinct ticket types even when both issue (7,0,1). Each remains bound to its owner and queue. A dedicated cell can use lifetime alone if stale references cannot exist.

Only exact successful reads publish here. A write reports known progress or explicit uncertainty before reuse. Reconcile partial effects before retry. A separate barrier establishes durability when supported. A coupled grant stays private until D04 commit. An already transmitted byte cannot be recalled.

## Audio and communications · no shared wait

At t=100 a filter reads completed mono block 99 (slot 3 of eight) and prepares 102 (slot 6). Choose H=4, F=3. If 99 is missing, report the gap and use a separate zero lane. Do not touch the live RX range. A stereo pair shares the intended interval and publication when bound as a group. Unrelated lanes continue. If TX misses its fetch cutoff, the adapter needs an independent fallback ready in time or the profile fails admission. The nominal TX lead is 1⅓ ms before producer and FIFO demands. Bound callback bursts and clock drift. Freeze grants through the first conflicting edit under D01.

The MIDI adapter still closes its D02 window at the configured cut. Ten Note Ons occupy 40 event bytes, with no sample timestamps at HAL. The next interval can be empty. Ordered releases and separate CDC RX and TX cursors continue even if storage is busy. Charge worst packet parsing and detach recovery. USB packets and callback periods may split or span blocks. TDM preserves source interval into receiver-local memory. Neither transport defines an extra family.

## Pixel output · one dirty tile

Bind a 240 × 240 RGB565 surface, top left origin, native 16-bit pixel words with HAL wire byte order. A tightly packed 16 × 8 tile at (32,16) has stride 32 bytes and extent 256 bytes. Validate geometry before the grant. For an embedded tile with parent stride 480, the covered byte span is 7 × 480 + 32 = 3392 bytes. Reserve the coherent rows and any touched padding. Use bounded row transfers or staging, never treat the parent rectangle as tightly packed.

The 3392-byte span carries only eight 32-byte rows. Without hardware stride, budget eight row submissions and completions or pack 256 bytes. Never send the gaps. Allow one writer per overlapping sink rectangle through the device effect milestone. Parallel transfers need disjoint targets or proved effect ordering. Disjoint sources alone do not suffice.

On pending freeze the source. On busy retain dirtiness and retry later. Collect done only after the declared sink transfer completes. That does not establish visible scanout. Repaint from the latest image after partial failure or cancellation and confirmed quiescence. A superseding frame may replace an unsubmitted local draft. Every accepted grant still retires. OLED page packing, strips and matrices use prepared geometry. APC feedback travels via MIDI.

## Control I/O · normalized reports

One aligned batch at the selected effective block carries a count and ordered records. Bind channel numbers to immutable meanings per session. The example admits five normal records and reserves two release positions in the same array. One four-byte count plus seven records costs 88 bytes, rounded to 128. Every reader accepts up to seven. Validate the entire report against remaining normal room before changing held state. At offset 5 button 0 goes down and encoder 1 moves −2 detents. Axis 2 clips high at 6. Contact 3 begins at (120,800) at 7. CV 4 reports −500000 µV at 8. HAL owns calibration. For an absolute axis use inclusive limits, clip then floor linear scaling to 0…65535. For CV apply the bound calibration revision, including polarity. Never label uncalibrated ADC counts as voltage.

If a sixth report overflows at 9, reject it whole. Append synthetic releases for 0 and 3 at 9 after any accepted ties, preserving last contact position. Publish the seven-record batch once. Deliver terminal loss once via session status after those records. Size the tail for simultaneous held state across intervals, even a button pressed in an earlier batch. At or after closure leave the published five untouched and reserve the next eligible batch for the two releases at offset zero. Bound delivery through shutdown, retain the old session until drained and prevent overtaking. Charge five channel checks if scanning this whole input map, seven reader visits and terminal notification plus rejected raw work. Drop old-session reports, invalidate continuous readings and require fresh state. Do not center an axis by invention. On a separate output a gate rises then falls at offset 12. Preserve both in order. Admit a physical sink only if it can meet the declared edge spacing and timing. A sampled boolean alone cannot represent that sequence.

A valid empty output batch holds level. A missed batch does not. Suppose a rise at frame 31 loses its scheduled fall when the next batch misses cutoff. Close grants immediately, cancel revocable queued edges and independently drive toward safe low. If an irrevocable high can still fire at 33, the final confirmed low must follow it, for example by frame 34. This illustrative two-frame deadline from frame 32 requires a proven queue bound, drain and hardware confirmation. Reject strict use without that guarantee. Report unreachable if the device disappears. Never wait for the control consumer to drain before starting safety work.

## Admission and Circuit profiles

At 48 kHz the 32-frame period is 666⅔ µs. A 2 KiB mono buffer covers 32 periods (21⅓ ms), stereo interleaved covers 16. The example needs 96000 payload bytes/s plus overhead. Admit worst delay from request eligibility through queueing, device, publication, observation and handoff before the first fetch, plus retirement before reuse. Sustained service must cover drain. At 150 MHz each core has 100000 cycles per block for all work. Charge each bounded call, IRQ, deferred work, cache operations and interference once. Two pages occupy 4096 bytes but only one supplies ready lead during refill. The archived R279 gap of 39112 µs would consume 58.668 blocks, requiring 59 ready blocks before margins. This stress comparison cannot bound a new provider. Prove repeated refill and return of the previous page through its last reader before reuse. A wire FIFO can need service sooner than a PB deadline. No fixed latency follows from the trace. Preload, use an admitted miss policy or reject.

Circuit Tracks and Rhythm use the same prepared ranges. At 120 BPM the R200 fixture hits lane A at 0, 3000 and 7000 frames, repeated 12000 later. At block 218 offset 24 apply automation and the flip before the final eight samples. A validated empty slot cuts to silence. A failed lookup or full queue cannot install an empty map. A late range causes a reported miss and safe silence, never a stale attack. Keep B alive through 24000 frames and Tracks chords polyphonic. Protect replacements from late releases.

For a scene boundary pin outgoing tails and incoming assets through their last readers. Before committing, bound simultaneous fills, release and choke bursts, control ties and both scenes’ SRAM. If two independent fills require one cell at once, serialize ahead with proven lead or reject the coupled transition. A 31/32 microstep may need both typed ranges ready before consecutive fetches, including decode time. At 7000 the old hit supplies 24 frames in block 218, then the replacement or silence supplies eight. Keep seeded decisions, file parsing, preservation and restricted export outside HAL. The unrestricted profile stays intact.

## Checks and limits

Syntax and assertions passed with the pinned sibling headers, GCC 12.2, Clang 14 and Arm GNU 12.2.1.

```sh
c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
clang++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
arm-none-eabi-g++ -mcpu=cortex-m0plus -mthumb -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
arm-none-eabi-g++ -mcpu=cortex-m33 -mthumb -std=c++17 -Wall -Wextra -Werror -fsyntax-only examples.cpp
```

No driver, hardware wiring, register map, queue implementation, storage policy engine or provider execution. DMA, native four-bit SD, PC/WASM parity, SRAM fit and physical deadlines remain unqualified.
