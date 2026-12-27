# D06 consumer review · pass two

**Approve.** No shared change requested.

## 1. Independent extension

I built a recorder for rail samples that could disappear between meter refreshes. Counter scans a borrowed mono block and accumulates exact signed PCM extrema with saturation. Its separate service entry publishes and clears a nonempty count. A rail sample is a diagnostic hint, insufficient to prove audible distortion.

In examples.cpp the first report publishes one. The second scan sees two rail samples and returns in 1001 modeled cycles against a 1000 limit. The report stays at one. With silent input next block the retained turn publishes two. The mandatory scan ran throughout. The test stops the job after a separate deadline fault and rejects replay of that release. A real overrun invalidates the timing assumption and requires review before reuse.

## 2. Remove the examples

CHECKS.md isolates the header with D03R, D02 and D01 before adding D04R and D05. No example imports or hardware SDK are necessary. Entry binds typed methods with and without a block argument. observe supplies monotonic test readings and checks their consumption. Only Core selects operations. This probe intentionally depends on the draft's clock read positions.

## 3. Coverage

| Shape | Evidence |
|---|---|
| P18 audio analysis, P03 conditioning path | Executed a D03R block sink with optional reporting on core 1. One sample window and no audio destination. |
| P24 prefetch, D05 storage | Core 0 collects a 2048-byte range. Pending returns idle. A ready transfer stays unpublished on a deferred turn. The next successful poll publishes byte 42. |
| P06 scene playback, P11 samples, P12 kits | By composition Tracks and Rhythm can retain the old scene or select silence if the next page misses its cue. No late retroactive hit. No file parsing or V08 playback tested. |
| P19 interpreted processing and P20 native extension | By inspection bounded native calls fit Entry. Preemption and interpreter recovery require independent support. |

Cadence requires publication by block 1. Core 0 starts its optional work check at cycle 60001, one past the protected threshold. It defers, finishes on time and misses progress. Block 2 reports the late success and rearms. This injected tight obligation illustrates failure. For admission a single turn, one allowed deferral, one completion block and 64 extra frames require 160 frames. The test rejects 159. This bound needs independently justified latency and deferral limits. One lane admits one outstanding page. Keep its generation pinned through collection and the last scene reader.

The returned late scan crosses cycle 100000. A separate post-tick sample also demonstrates a late external tail despite an on-time report. The nonreturning entry runs in a child process. An independent timeout observes entry and terminates the child. No tick report can be assumed in that case. Real systems need a separate supervisor, output fallback and quiescence policy.

## 4. Planner uniformity

Both cores use Core::prepare at 150 MHz and 48000 frames/s, 32 frames per release. Each gets 100000 cycles. Values below are illustrative inputs.

| Core | PB | RR | Service | Margin | Spare |
|---|---:|---:|---:|---:|---:|
| 0 | 0 | 4000 | 30000 | 6000 | 60000 |
| 1 | 1000 | 2000 | 14000 | 6000 | 77000 |

The scan closure models 680 cycles including binding and job overhead plus 32 rail tests at 10 each. Core 0 uses the same admission path for a service-only owner. Reducing PB to 999 or sharing the reporting owner across cores fails. Both original bindings remain usable. Plans, entries and owners stay fixed until stopped reconfiguration. Spare capacity grants no extra turn.

The overlap model assigns the page to a dedicated DMA bank and the recorder input to another. The host executes serially on disjoint objects with a pending transfer across the first scan. No physical placement or parallel transfer was measured. For deployment verify the linker map for separate SRAM banks, SRAM-only PB code and data, stack and helper closure, bus priority, DMA channel, IRQ routing and service costs under contention. Protect earlier HAL deadlines separately. Host samples are synthetic and provide no WCET evidence.

## 5. Unused cost

On this host each Core takes 32 bytes and each bound Entry takes 24. A 16-byte Cadence is allocated only for monitored progress. The two optional turns together add 48 bytes of table storage. The empty core takes one final clock sample, PB alone takes three and a successful PB plus RR takes five. The deferred PB plus RR path takes four. There are no scheduler checks within the sample loop. Each executed entry uses one indirect invocation. Empty lists retain fixed plan fields and a count check. Measure target costs separately.

## Revised binding and playback

The original two-core probes passed unchanged on v2. CHECKS.md additionally rejects a member accepting a 32-bit block index. The usable forms include the recorder's exact Block and argument-free members and the free play function in listen.cpp. The preview narrows its index locally only within its fixed 3000-block phrase.

The offline player drives Core::tick once per 32 frames. A single owner runs both the mandatory melody and the background chord preparation. Blocks 1498 and 1499 are the only opportunities to arm a change for block 1500. A simulated 12001 cycles against a 12000 reserve defers service without missing the block deadline. Cadence tracks the cue during this window. One deferral still yields the normal PCM. Two miss the cue and suppress only the harmony. The owner chooses this musical policy. No scheduler extension was needed.

Native and browser PCM matched for all three settings. The preview uses a 96000-float WASM buffer plus a Web Audio copy. Neither belongs in the core. Pre-rendered sound demonstrates the effect of scheduling decisions. Browser playback does not establish real-time execution on any target. Physical bank placement, watchdog behavior, worst-case costs and full Circuit replay remain open.
