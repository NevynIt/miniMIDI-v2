# R12 measurements · 19 December 2026

**Keep the original files. Skip compulsory defragmentation and file attribute changes.** On this card, 72 of 75 SoundFonts, 702 of 702 WAVs and all 32 presets were already contiguous. Three SoundFonts occupied 2, 4 and 7 runs. None needed the FAT read-only flag for playback. The fixture only reads. Setting an attribute would change card metadata and would not establish physical layout or validate a binding.

**Live result.** The final 75 s USB test on A played 227 MIDI notes through two original instruments, including five unsignalled replays and two fresh improvisations. It reported zero missing sample frames in 56,257 render blocks. Six layers and the 800 kB/s setting retired 98 older layers. That shortens sustain. The limit depends on the bank, chord and card.

## What was measured

Board A was the YD-RP2040, 125 MHz, one active core, SPI1 at 20.833 MHz, SDHC, FAT32, 512-byte sectors. The harness ran entirely in SRAM. USB audio here is a **digital return** from the sampler itself. Local speakers and microphones stayed off. The source bank and XML/WAV data remained on A. The local browser received the selected metadata ranges for indexing and on-board CRC results. No source PCM, private file names or card locations are in Git.

| Original | Files | Regions | Original bytes | Index bytes |
|---|---:|---:|---:|---:|
| Stereo piano, SF2 | 1 | 24 | 10,261,494 | 1,272 |
| Loose preset with 16 stereo 24-bit WAVs | 17 | 16 | 26,735,072 | 2,365 |
| Both on Program Change 0 and 1 | 18 | 40 | 36,996,566 | 3,605 |
| Fragmented GM bank, selected kit, organ, piano and six boundary probes | 1 | 87 | 241,069,824 | 4,469 |

The larger bank yielded 143 presets and 3,323 regions after skipping one invalid loop. Keeping the original sample rate mattered for a 3,753 Hz region. mMedia reports unsupported content. A single 528-region preset exceeded A's 16 KiB index capacity. The optional key-range editor preserves alternate takes, releases and velocity layers inside the selected range. A separate set can reuse one bank across presets without duplicating its file record.

## Two different waits

1. **Verify and bind the set.** Checking all 18 originals took 32.4 s at first load and 36.4 s after 70 trials. All fingerprints still matched. Both checks and the trials covered 198,159 sector reads without a card error. The 241 MB bank took 212.3 s with single-sector reads, 154.9 s with multi-block reads. Do this at installation or session setup. A firmware version with persistent validated bindings could pay this less often. Today a fresh fixture pays again.
2. **Play a note.** Under the timer fixture a warm single piano key first produced nonzero audio at 0.14 ms, including a 100 µs scheduling guard. Its cold median was 14.72 ms using the map and 21.58 ms using file seeks. The 24-bit instrument measured 0.13, 9.36 and 12.10 ms respectively. Five runs per combination. These are internal times, excluding USB and acoustic latency.

### Fragmentation test

Five interleaved pairs at each of six actual breaks in the 241 MB bank. Each pair played the same dry sample passage for 25,600 frames, with tuning and envelope fixed to isolate I/O. The boundary fell within the passage. All **30 pairs** had equal stereo PCM CRCs. Neither path starved or missed a deadline. Median cold start was 23.38 ms through FatFs and **6.77 ms** through the bound runs. The ranges were 10.41–32.16 and 6.63–7.43 ms. Separate multi-block runs confirmed the boundary matches. A single observed card and six boundaries cannot establish worst-case behavior on heavily fragmented media.

### Stream and CPU limits

64-frame blocks at 48 kHz allow 1,333 µs. The timer includes stereo checksum work. A separate refill path reads 2 KiB at a time. DMA clocks each sector and checks its CRC16. The following table compares five repeats of the same 640-block piano chords per method. It pins the whole piano's attacks without key selection. Counts are **blocks with missing data across all five repeats**.

| Keys | Mono streams | CMD17 single | CMD18 multi | Peak render µs, multi |
|---:|---:|---:|---:|---:|
| 1 | 2 | 0 | 0 | 263 |
| 2 | 4 | 0 | 0 | 467 |
| 3 | 6 | 0 | 0 | 673 |
| 4 | 8 | 12 | 0 | 880 |
| 6 | 12 | 3,135 | 3,135 | 1,291 |

Six keys first ran short in block 14. The earlier eight-key trial also exceeded the CPU budget at 1,705 µs. The separately measured single-key Ember effect increased peak render from 263 to 406 µs on piano and 181 to 324 µs on the WAV instrument. With all 40 starts available the same pedal, restrike, program switch, CC and Ember passage had 57 starved blocks on single-sector reads and zero with CMD18 in five repeats. The live USB path uses multi-block reads.

In the 87-region GM trial the same cache policy spent about 67 ms preparing 57,190 bytes for all regions. The organ needed only two additional pages to sustain 96,000 output frames. A 16-hit drum pattern through Ember took 905 µs peak at a six-layer cap. Each repetition retired 43 layers as later hits arrived. The unlimited experiment had run to 16 layers and overrun the deadline. The bounded version played five times with zero missing data, late blocks or clipping, with 12 dB headroom. The selected velocity-layered piano was clean at one and two keys. Four simultaneous keys missed 56 layer-frames in block 7 on each repeat. A prepared set does not guarantee any fixed polyphony across different instruments.

### Unannounced MIDI over real USB

The host opened A's own PCM source. It sent note on/off, Program Change, CC120 and CC91. It generated the new improvisations on the host one strike at a time after the player was active. USB carried only the immediate messages. No scheduled note data or random seed was supplied to the Pico. The 5 s control played dry piano, the loose WAV preset and wet piano. Its first 40,960 dry stereo frames matched the timing renderer by CRC after aligning to the first nonzero sample. In the final control, 5,002 USB preload callbacks produced five layer attacks and five releases with no clipping, gaps or SD errors. This checks digital samples, not acoustic latency.

For the comparison, the host replayed seed 1560745901, 32 notes on 29 distinct program/key pairs, random velocities 30–127, alternating Ember, 170 ms holds and 100 ms between release and the next strike. The piano kept its release and the loose WAV instrument its long tails. The cap was six layers with whole-note retirement. The 80 KiB and 112 KiB trials each divided their PCM space equally between all 40 starts and a rolling window. Each column represents one run per limit.

| Demand limit | Short blocks, 80 KiB | Short blocks, 112 KiB | Retired layers, 112 KiB | Mean / max µs to next render, 112 KiB |
|---|---:|---:|---:|---:|
| Off | 296 | 25 | 18 | 909 / 2,132 |
| 1,000 kB/s | 1 | 0 | 16 | 774 / 2,209 |
| 800 kB/s | 2 | 0 | 14 | 919 / 2,086 |
| 600 kB/s | 2 | 0 | 18 | 715 / 1,673 |

These times start when the firmware consumes the USB MIDI packet and end at the next internal render. They exclude host buffering. Counts refer to voice data unavailable in a block, independently of USB write failures. Identical notes can see different stalls on different passes. Running without a byte budget exposed the cost of the 24-bit tails. Retiring a tail sooner can avoid several later steals. The 800 kB/s setting is a working starting point, with an explicit tradeoff in sustain.

With the original 56 KiB / 56 KiB split, across the seven 800 kB/s passages the host sent **224 note-ons**. All had attack data available and none were dropped. Five passages (160 notes) were newly randomized. There were **3 starved blocks in 52,505**, all on one new passage (seed 397972535, longest page 8.387 ms). This is 168 missing layer-frames, not 168 missing notes. The allocator retired 102 layers, including fading tails. No clipping, rejected USB writes or card read failures were counted. The upper bound on the observed MIDI consumption to next render was 2.316 ms for these passages.

**Final change.** Six layers can request up to four pages each. Retaining 25 streaming slots leaves one spare, so the USB profile puts the remaining 31 slots into attacks. This changes 56 / 56 KiB to **62 KiB of starts and 50 KiB of streaming**, about 9.44 ms of starts at root pitch on this set. There is no key prediction. Two fresh 32-note passages and the five older overlapping passages, including seed 397972535, yielded **0 short blocks in 52,505**, 0 cold or dropped attacks, 340 layer starts and 98 retired layers. The longest observed wait to render after accepting a note was 2.321 ms. The longest SD page was 8.700 ms. Including the five-second reference capture gives 345 starts and releases, 953 MIDI packets and 72,887 sector reads. Peak render was 839 µs. The largest USB service interval was 2.410 ms. A successful write counter alone cannot rule out every bus or host discontinuity. See [individual digital trials](tests/usb.csv). The 80 KiB build had no per-passage page timer.

One earlier five-second run with 112 KiB produced 34 short blocks, despite a correct opening PCM checksum. A timing pass immediately before it logged a 19.36 ms page fetch. This does not isolate a cause. The finite attack windows cannot cover arbitrary stalls. The first handback read and one repeated probe read also disagreed with the expected firmware. Three further 49,152-byte reads, including an uncached read, and a fresh guarded baseline all matched. The board needed no write. The digital build is SRAM-only and the card was never modified. The final RAM image began with SHA256 6306dca26865. The exit check and a separate baseline check both verified the original 49,152 bytes, advancing heartbeat, idle PIO and audio pins. The probe released A with slot 0, UART disabled and no pending work.

## Browser, reference and memory

mMedia revision `b48cc85` on `labs/mmedia` contains the browser component and generated WASM. All six Playwright cases passed, including generated SF2 and loose preset playback, keyboard and MIDI program selection, mobile width, trimming, set export and reopen, altered same-size media, bad paths, missing sources and alternate/release triggers. The native address and undefined behavior checks exercise layer selection, voice and stream limits, program changes during sustain and re-attack, loop wrap, interpolation, final frame, malformed ranges, on-demand reads, blind attack coverage and a byte comparison between the assembled and frozen Ember program over the 128 CC values.

The [reference test](tests/reference.py) used a generated sine SoundFont and FluidSynth 2.4.6 in Chromium. MIDI 60, 67, 72 yielded 220.493 / 330.373 / 441.004 Hz from the native sampler in WASM versus 220.503 / 330.388 / 441.004 Hz from FluidSynth. Steady-tone correlation exceeded 0.99999 after gain and phase alignment. This tests pitch and waveform, leaving desktop envelope and effect parity open.

| Memory | Measured or compiled size |
|---|---:|
| RP2040 player alone, 56 slots | 123,340 B |
| Complete digital fixture code, data and BSS in SRAM | 240,940 B |
| Arithmetic remainder of 264 KiB before stack and runtime reserves | 29,396 B |
| Cortex-M33 player alone, 112 slots, cross-compiled | 239,372 B |
| Arithmetic remainder of 520 KiB before firmware, sidecar, stack, USB and other tasks | 293,108 B |

The planned **RP2350 plus 8 MiB PSRAM** has no physical timing result. [The host model](tests/model.cpp) uses the real two-instrument index, simultaneous piano pitches, the 50/50 attack and streaming split used for the timing comparison and 4,032 optional external pages of 2 KiB. This leaves 128 KiB for external metadata. Its associative map is a host simulation. It repeats [152 measured RP2040 CMD18 page times](tests/page-us.txt), median 1,428.5 µs and 99th percentile 1,863 µs. Hits cost an assumed 60 µs. The model omits CPU cost and bus contention. It cannot certify polyphony.

| Piano keys | 112 slots only, SD reads on passes 1 / 2 | Plus external cache, passes 1 / 2 | Short blocks over both passes, without / with |
|---|---:|---:|---:|
| 2 | 152 / 152 | 152 / 0 | 0 / 0 |
| 4 | 246 / 246 | 246 / 0 | 0 / 0 |
| 6 | 412 / 412 | 401 / 1 | 0 / 0 |
| 8 | 518 / 518 | 471 / 3 | 3 / 2 |

Repeated notes benefit visibly. A first-time eight-note strike still ran short in block 13 even with external cache. Keep a broad attack allocation as the first use of more memory. On target silicon, measure cold unpredictable chords, simultaneous SD fills and external memory reads, and contention with USB. A warm repeat alone overstates live capability.
