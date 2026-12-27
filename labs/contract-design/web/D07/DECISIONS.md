# D07 · Approved streaming and storage contract

The header and acceptance answers are unchanged from revision `c8c33cc40eaa15ea1b3ab89dc3b68b2c3686bdb0`. The Consumer Engineer supplied the examples, library, renderer, player and verifier.

| Approval | Git revision |
|---|---|
| Planner | 9c8596f4b3e64051c20f402a435987238f676c52 |
| Runtime | 01c5eb9519290eee5527cfd9bab84fc406736169 |
| Consumer | 059cd2fd789fb3a5a0e18c3b88aef1e192e30403 |

## Five tests

1. **Independent extension.** A waveform preview stores two peak bytes per stereo block. With its first drain stalled, two 512-byte pages fill and the 513th pair is refused. The owner discards the incomplete candidate. A short write leaves the old image visible. A fresh complete candidate can replace it.
2. **Isolation.** D05, D04R and D01 suffice for the header. Each page has a separate D05 lane. A borrow covers one quantum even when ready credit spans multiple pages. Close removes read access immediately. A pending transfer still needs retirement.
3. **Coverage.** A mono loop crossed two wraps including a 64-byte tail. Stereo input, mono recording and preview ran together for 256 blocks with delayed, overlapping simulated requests. The browser demonstrates a missed refill. The remaining mappings below include design inspection.
4. **Uniform preparation.** Check actual aligned byte ranges, object lifetime, maximum request, reachable priming level and least remaining cover at any refill edge. Three pages of three quanta gave the planner nine nominal slots but only seven ready initially and five after a wrap. Reject a deadline that only the nominal geometry can satisfy.
5. **Unused cost.** Three 2 KiB pages occupy 6376 bytes per consumer window on x86-64. The optional preview adds 1192 bytes and a 64-sample scan per block. Revision costs one pointer when used. One dispatch and one retirement per page replace the earlier R269 fixture's 19 service turns per KiB. Charge actual adapter, synchronization and bus costs separately. Prefer resident storage for tiny loops.

## Coverage and admission

The full 57-unit and 90-capability matrix is in D07/v1/analysis.md at ae7a3ed50ec607959cc82c22af24f11f44cc2805.

| Area | Responsibility |
|---|---|
| P11–13, P24 | Stream sequential zones, preload unpredictable flips and pin old generations |
| P17–18, P21 | Convert and analyze while borrowed, drain takes privately, keep filter history separate |
| Other processing | Schedule cues, route, mix and maintain voices or local DSP history outside Window |
| L05–08 | Validate immutable assets, own handles, decode, synchronize and recover committed metadata |
| Interaction and other libraries | Request prepared changes and display readiness without owning transfers |
| Engine, HAL and tools | Budget D06 service, provide synchronized D05 completion, map SRAM and rehearse faults |

At 48 kHz mono PCM16 consumes 96000 bytes/s and stereo 192000. Adding the preview to stereo playback and mono recording gives 291000 bytes/s before overhead. With one page unavailable, three full 2 KiB pages cover 64 mono or 32 stereo blocks. A single 40 ms stall plus four guard blocks needs at least three mono or five stereo pages. Repeated delays also require sufficient throughput and bounded cumulative shortfall. In the 16 KiB stereo replay every read-only trace passed, while three of four mixed traces lost blocks. Keep concurrent saves outside default admission.

For both Circuit Tracks and Rhythm, prepare scene bursts before the cue. Four independent 2 KiB flips need 8192 payload bytes plus old pinned generations and transfer state. Preserve absent cuts, independent sustained Tracks voices, choke and stale releases. Full frame 31/32 timing, repeated flips, sustained chords and remote lead compensation remain V08 checks. No file conversion or device parity claim follows from the player.
