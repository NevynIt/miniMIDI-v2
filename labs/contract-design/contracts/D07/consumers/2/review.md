# Streaming consumer review · pass two

**Approve.** No missing common operation surfaced.

## 1. Independent extension

I added a waveform preview for a take editor. summarize reads interleaved stereo while the block is borrowed and records two unsigned peaks per block. The independent Peaks sink packs 256 pairs into one sector. All pairs in duplex match 255 and 127 for inputs −32768 and 16384. No audio history is retained.

missedCue stalls the first drain. Two pages fill and the 513th pair is refused. The owner closes, confirms cancellation and discards the failed candidate. In interrupted a short write of one byte out of two leaves the current image intact. A fresh window drains a complete pair. The owner publishes a new immutable identity and rejects a competing stale publication while the old reader stays pinned. This models visibility only. The caller must validate the reopened object and synchronize metadata before publication in a real save.

## 2. Remove the examples

CHECKS.md compiles the header in isolation with D05, D04R and D01. The consumer imports only D07. The public comments explain the direction convention. A const element lets the device read a recording page, while the producer receives a writable front. Transfer only holds the caller's descriptor and echo. No extra buffering or progress engine is needed.

## 3. Coverage

| Area | Evidence and limits |
|---|---|
| P11 sample playback, P12 kits, P24 prefetch | longLoop consumes two wraps plus one block of a mono 15009-block slice at byte offset 512. The 64-byte tail wraps to the correct start. missing storage returns zero bytes and fails. |
| P21 tape, P17 conversion | duplex preloads three stereo pages and converts 256 blocks to a mono take. Input and output requests overlap at block 31. Four blocks pass before delayed read completion and five before write retirement. Both streams drain. |
| P18 analysis | Executed peak extraction, full sink refusal and independent partial final page. |
| L06/L08 catalogue and save | Executed interrupted staging and pointer publication. Filesystem validation, crash recovery and durable commit remain external. |

For both Circuit Tracks and Rhythm a candidate scene needs sufficient lead before its cue. missedCue closes an unready candidate while pending. Exact late completion drains it without exposing any samples. Existing scene readers keep separate pinned generations. The tests cover shared readiness, burst pressure and lifetime rules. They omit file import, launch sequencing and full V08 playback. Random sample flips need resident data or prevalidated independent windows.

## 4. Planner uniformity

At 48000 frames/s and 32 frames per block the rate is 1500 blocks/s. Each row gives the steady full-page case.

| Stream | Bytes/s | Page bytes | Pages | Requests/s | Gap budget in blocks |
|---|---:|---:|---:|---:|---:|
| Mono read or take | 96000 | 2048 | 3 | 46.875 | 64 |
| Stereo read | 192000 | 2048 | 3 | 93.75 | 32 |
| Peak pairs | 3000 | 512 | 2 | 5.859375 | 256 |

admit checks one shape-independent rule against per-window memory, aggregate sustained rate, maximum request and worst guarded service gap. Stereo plus take plus peaks requires 291000 bytes/s. The hypothetical 320000 profile passes with 32 blocks of gap. 288000 fails and stereo refuses 33 blocks. At a loop boundary one of two remaining mono pages can contain just one block. The minimum becomes 33, tested against rejection of 34. This calculation assumes at most one short resident page. Preload or separately bound shorter loops and refuse unknown media tails.

Each window permits one outstanding request. Budget three adapter slots for independent simultaneous activity or prove serialized dispatch and queue delays within the gaps. A serialized owner starts whole ranges and collects after quiescence. Keep windows in internal SRAM through retirement, backing generations through the last reader and private takes through validation. The adapter simulation does not establish physical overlap, D06 service cadence, controller alignment, IRQ load, bus arbitration or sustained SPI or four-bit SD rates. The prior 19-turn prototype imposes no API minimum. Measure those bounds separately before admitting hardware.

## 5. Unused cost

Host stereo and take windows occupy 6376 bytes each including 6144 payload bytes. Together they cost 12752 bytes before adapter scratch. Enabling the preview adds 1192 bytes and a scan of 64 samples per block. Omitting it removes that scan, sink and transfer. Revision separately occupies eight bytes. Direct front and advance do no device dispatch or page copy. A full stereo page amortizes one start and finish across 16 blocks. Page metadata and active state remain per window even on preload. No timing qualification follows from these host sizes. Physical device qualification remains open.

## Revised borrow rule and playback

The original probes passed unchanged on v2. In listen.cpp the player primes three independent 30-block pages. Each front view supplies exactly 32 mono samples and goes out of scope before advance. The displayed count comes from ready across the whole window. The preview uses 1920-byte pages for musical alignment. A physical sector adapter would need separate staging or a different page choice.

After block 1439 the next request has 60 blocks of cover. At block 1500 native C++ and Chromium both report 90 ready with ordinary service, 30 when a delayed page arrives just before consumption and zero when it arrives one block later. In that last case close suppresses the rest of the line, the pending request retires on block 1501 and the independent bass continues. This simulates one exceptional delay with fast subsequent refills. A sustained 60-block interval between pages would not feed a 30-block page consumer.

Native and browser PCM matched byte for byte in each mode. The first two modes produced identical phrases. The late case changed only the second half. The offline preview reserves 96000 floats for playback and 3000 unsigned counts for synchronized feedback plus a Web Audio copy. Neither buffer is a Window requirement. These results cover digital playback. They do not measure media latency or speaker output.
