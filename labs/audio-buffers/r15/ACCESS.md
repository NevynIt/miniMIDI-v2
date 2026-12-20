# Tape access for an effect

[Experiment and results](README.md) · [Slot operation](tape.hpp) · [Storage simulation](service.hpp) · [Queue costs](results/space.csv)

Keep the ordinary miniMIDI track ring for immediate sample access. Give a long delay or looper a separate tape with a declared length and head motion. **The effect consumes 32 stereo frames at a time and never waits for storage.** This is the contract exercised by the R15 offline model. A firmware storage adapter still needs timing measurements.

## Choose a bank when loading the patch

At 48 kHz, stereo signed 16-bit samples cost 192,000 bytes per second. Resident tape holds uncompressed PCM in complete 480-frame blocks. Choose a bank and reject a length that will not fit. Keep the requested duration exact. An explicitly selected shorter effect is another patch.

| Modeled bank for history alone | Maximum in whole blocks | Exercised |
|---|---:|---:|
| 64 KiB of RP2040’s 264 KiB | 0.34 s | 0.32 s |
| 256 KiB of RP2350’s 520 KiB | 1.36 s | 1.28 s |
| 8 MiB external PSRAM | 43.69 s | 30 s |
| 61,440,000-byte file, including tags | 300 s | 30 s and 300 s |

These internal memory reservations are examples. Budget working memory separately. The 30-second echo leaves 2,628,608 bytes of the modeled PSRAM bank free. The five-minute loop needs 57,600,000 bytes of PCM. Use streaming on either processor for that duration. The model puts no tape history in firmware flash.

## The effect’s view

1. Choose a forward writer and one main reader at the same position. Optionally add a reverse reader at −1× or a reader at +2×. The reader path is known before prefill. Unplanned seeks or direction changes need a fresh prefill or a resident ring.
2. Start from blank tape. One window lasts 10 ms. At its start the previous window’s replacement becomes visible. Latch all requested input pages before changing the current page. Two heads meeting the writer see the same old samples. This convention applies locally to the tape.
3. Call `Effect::slot` fifteen times with offsets 0, 32, …, 448 into that window. Each call consumes live stereo input and produces separate monitor and replacement samples. Keep the inputs stable for all fifteen calls. Only the storage worker touches the file.
4. Advance 480 frames even on a miss. The last window closes on drain. A deliberate musical jump or a missed window does not cause earlier samples to be replayed.

For each channel, divisions truncate toward zero. Clamp each final result to the signed 16-bit range. Feedback is an integer in ten-thousandths held from each R05 control point until the next, with positions relative to the tape start.

```text
replacement = clamp16(live + trunc(old × feedback / 10000))
monitor     = clamp16(trunc((live + old) / 2) + trunc(moving / 4))
```

The moving head contributes only to the monitor. Given frame zero input (12,000, −8,000), feedback 4,200 and silence after the first turn, the main reader on a 30-second tape returns that pair at frame 1,440,000 and (5,040, −3,360) at 2,880,000. The monitor halves those returns. [Probe values](results/probes.csv) distinguish the three signals.

## How the worker serves a window

All offsets start at zero. With `P` pages on tape, window `n` reads and replaces page `n mod P`. Reverse starts at the last frame of page `P / 2` and decrements one frame at a time. Double speed starts at the first frame of that page and takes every second frame from two consecutive pages per window. Both wrap at the exact tape length. Filtering for pitch changes is outside this test.

- A file page is 2,048 bytes, little endian. Three 32-bit words contain magic `0x3531544d`, physical page index and lap. Then come 480 interleaved left/right pairs, 112 zero bytes and a CRC-32 over the first 2,044 bytes. Blank pages have lap zero. Replacing a page increments its expected lap.
- For page `p` needed at window `n`, the expected serial is `n + ((p + P - (n mod P)) mod P)`. Its integer quotient by `P` gives the lap. This identifies the last closed version even across a head crossing. A queued immutable write can supply a planned read directly. Defer a request for a version still being built.
- Reserve a read queue of depth `D` **per input page per window** and one FIFO of `D` writes, including the write in flight. Prefill before starting. On each boundary, enqueue the previous result, consume the latched inputs and reserve the window `D` steps ahead. One virtual worker serves the earliest deadline, with reads winning ties. An operation runs to completion. A read finishing on the deadline counts.
- Silence only the affected source page on late completion, wrong lap or index, or damaged contents. A missing half of the 2× pair affects 240 output frames. Keep other sources and dry input live. Discard expired completions. A full writer drops the newest whole page. The old lap on disk will be rejected when read. A missing main signal can remain audible through later feedback.
- In [events.csv](results/events.csv), mask bits 0, 1 and 2 identify main, moving and second fast page respectively. A write drop at window `n` lost window `n − 1`. The timing-only sweep counts misses and drops. CRC, old laps and effects on samples require the full PCM runs.

## Plan internal memory and service time

The subtotals include six 1,920-byte working buffers, 88 bytes of controls, a 1,024-byte checksum table and `D × (2060 × read lanes + 2052)` bytes of queues. Allow additional space for the actual adapter, filesystem, stacks, code and other instruments. The host test’s flat reference and trace tables are excluded.

| Heads plus one writer | Read lanes | Bytes at D = 8 | Bytes at D = 32 | File bytes/s | Resident bytes/s |
|---|---:|---:|---:|---:|---:|
| Main | 1 | 45,528 | 144,216 | 409,600 | 384,000 |
| Main and reverse | 2 | 62,008 | 210,136 | 614,400 | 576,000 |
| Main and 2× | 3 | 78,488 | 276,056 | 819,200 | 768,000 |

**RP2040.** Eight pages and reverse leave 3,528 bytes of the example 64 KiB allocation. A 2× head needs a larger allocation or fewer pages. At depth 32 the 2× subtotal exceeds the entire chip’s SRAM.

**RP2350.** Depth 32 and reverse fit the example 256 KiB allocation. For a 30-second echo, resident PSRAM removes dependence on file stalls if the bank is present and fast enough. At an illustrative 20 MB/s, the raw payload alone takes 192, 288 or 384 µs per window for the three head patterns. The model does not time the bus, CPU or contention.

**For integration.** Budget one write plus all read lanes within 10,000 µs on average, with margin for other users. Measure the longest runs of slow service too. Eight pages absorbed a single extra 50 ms across the tested trace set. Thirty-two absorbed 250 ms. A sustained deficit eventually consumes the reserve. Before combining a sampler and tape on one device, the missing evidence is a mixed read/write trace including allocation, flushes and competing reads. R13 measured reads only. No queue depth here guarantees uninterrupted physical playback.
