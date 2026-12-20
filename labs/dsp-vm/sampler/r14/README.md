# R14 · A palette larger than RAM

**A played a 278 MB palette with 112 KiB of PCM memory.** Six simultaneous piano layers, four looped keys and three stereo WAVs each passed separately through Ember. Four stereo WAVs ran dry by the sixth block. Full source verification took nearly three minutes. Keep a verified palette armed across program changes.

## What plays

R12's private `suite.mmi` and `bank2.mmi` are combined **in host memory**. [The join](palette.py) checks both header CRCs, rebases the file, region and string offsets and renumbers programs in bank 0. No PCM is embedded. The 8,042-byte result describes 19 originals totalling 278,066,390 bytes. The large SoundFont alone is 241,069,824 bytes and the selected regions in it describe 16,837,688 bytes before alias removal. The remaining originals are a second SoundFont, a loose Decent Sampler preset and its 16 WAVs. These are selected R12 programs, with 127 regions across 11 slots. Six slots remain the R12 range probes. The small test cut of the GM piano covers selected keys, including C4, E4, G4 and C5.

| Piece | What arrives |
|---|---|
| kit, capped | Eight velocity-sensitive hits, every 125 blocks. Capped permits six layers and can steal a whole old note. |
| organ | C4 held on the compact native loop. |
| layers | Velocity 100 on up to four keys in the GM piano. The longer loops cross SD page boundaries. |
| stereo, overlap | Simultaneous two-region notes in the other SoundFont. Overlap retriggers at block 256. |
| octave | Multiply the selected stereo voices' pitch increment by two. Zone selection stays fixed. |
| loose | Simultaneous packed stereo PCM24 originals, with R12's variation selection. |
| change | Repeated C4 at velocities 33, 34 and 107, sustain, organ, program change before note-off, stereo piano, CC74 and two loose-preset strikes. |

[The driver](palette.hpp) sends the current MIDI events at the start of each 64-frame block. Preparation has no access to the piece, keys or score. The host chooses each take after uploading the index, then sends the take to A **after** the cache has armed. No future note is used to fetch a tail. Both channels run the same [Ember VM insert](../../studio/ember.dsp) in Fixed16 unless the row is explicitly dry. Peak levels have two bits of headroom. There is no physical playback, recording or listening test.

## Physical A · RP2040 at 125 MHz

**Start with 17 rolling pages, shared attacks and a short first refill.** This leaves 39 pages of the 112 KiB PCM arena for the attacks, including the complete organ loop. Preparation used 79,760 bytes there. 89 distinct source ranges cover 127 regions. Each ordinary attack has about 7.43 ms at its source rate, less when pitched up. The streaming area holds 17 × 2,048 bytes. Each voice still has its own pitch, envelope, velocity and lifetime.

```text
Private MMI1 → A checks lengths + CRC32 → 25 runs on this mount
                                  ↓
SD originals → SPI1 + DMA → staging → internal pages → voice mixer → Ember L/R → CRC32
                                ↑             ↑
                         foreground only   timer every 64 frames
```

[Measured runs](results/rp2040.csv) use 48 kHz stereo. The table uses 17 pages and the new layout. No row in this table missed its render deadline. The first nonzero PCM is timed from event service to completed digital samples, before the checksum. These numbers exclude MIDI transport, arming, any wait up to the next block and hardware playback.

| Workload | Duration | Peak layers | First PCM | Worst callback | Source gaps |
|---|---:|---:|---:|---:|---|
| Organ | 2 s | 1 | 296 µs | 323 µs | 0, no live reads |
| Repeated notes and four programs | 2.8 s | 5 | 298 µs | 754 µs | 0, eight attacks and eight releases |
| Four looped piano keys | 8 s × 2 | 4 | 671 µs | 698 µs | 0, all four voices wrapped |
| Stereo piano C–E–G | 4 s | 6 | 915 µs | 942 µs | 0, four distinct regions |
| Stereo piano up an octave | 2 s | 2 | 420 µs | 447 µs | 0 |
| Three loose stereo 24-bit WAVs | 4 s | 3 | 600 µs | 627 µs | 0 |
| Eight drum hits with a six-layer cap | 1.33 s | 6 | 421 µs | 912 µs | 0, **20 layers retired** |
| Four stereo piano keys | 2 s | 8 | 1,159 µs | 1,186 µs | 931 blocks, first at block 6 |
| Four loose WAVs | 2 s | 4 | 742 µs | 769 µs | 1,484 blocks, first at block 6 |

The timer deadline is 1,333⅓ µs. Block numbers start at 1, so block 6 covers **6.67–8.00 ms**. An underrun anywhere in a block counts once. Missing voice frames accumulate across layers. The player advances time, dropping missing samples. A late interrupt is counted independently. After a deadline miss the fixture slips the next deadline to leave time for storage. Such a run has failed. No measured audio was sent to an output.

### What changed the result

- **First read.** A rolling page starting right after a short attack often crossed five sectors. The optional [R14 grid](../player.hpp) ends the first refill on a 512-byte boundary when the frame layout permits. Subsequent reads fetch 2,048 bytes for PCM16 and 1,536 for packed PCM24. A short last page stays inside the region. All active voices compete by time to playback. The compact loop stays pinned, and lookahead follows long loops back to their starts.
- **Controlled comparison.** On the same build at 13 rolling pages the stereo triad missed 379 voice frames in five blocks with the original layout. Short first reads brought live sectors from 4,955 to 3,984. Two repeats had no gaps and matched the independent untimed FatFs reference, checksum `49c5998e`. Six layers shared four regions and ran at different pitches. This is a result for these notes. A second six-second take at 19 pages also completed cleanly.
- **Repeatability.** At 13 pages the four-note loop passed once and lost seven voice frames at block 14 on a repeat. Both 17-page takes matched `ebb07268`, as did the untimed reference. The long loops still needed 711 live refills in the second half of each take. The organ needed none. Even the clean tests provide no bound on future stalls.
- **Attack sharing.** Three loose WAVs with 13 rolling pages and the original grid had two gaps with separate attacks, none with sharing. The shared prefix grew from 6.23 ms to 8.22 ms. With the new layout, both 13 and 17 pages matched the reference `4a2493ae`.
- **Real effect cost.** On the 20-page program-change test, bypassing Ember dropped the peak from 751 to 608 µs and changed the digital checksum from `829abffa` to `b86b4531`. The wet result matched the untimed reference. These are whole-callback peaks including mixing, event work, accounting and checksum. Foreground reads have less time available even when every render finishes on time.
- **Drum tails.** The uncapped 13-page kit reached 16 layers, stole five and still missed 38 deadlines, first at block 376. Its first source gap was at block 257. Restricting the kit to six layers preserves new hits at a steep cost in shortened decays. The cap is an explicit experiment. The other tests leave the 16-layer ceiling and disable the automatic bandwidth budget.

### Three different waits

1. **Cold integrity check** took 171.35 and 171.82 seconds in the two sessions. A read and checked all 19 originals, including the preset itself, before binding the index. This is separate from directory discovery and host upload. Run full verification outside performance, retain the checked binding only for this mount and invalidate it on media change.
2. **Arming** the entire verified palette at 17 pages took 84.55–90.31 ms. Once armed, program changes needed no reload. The start data was read before any MIDI events.
3. **Playing** produced the first digital block in under a millisecond for each passing row above. At twice normal pitch the cache gives roughly half the time to refill. Two octave-up keys already missed block 4 at 13 pages.

## RP2350 · storage model only

Both SRAM fixtures cross-compiled. The table counts the span through the end of BSS, the 8 KiB stack and the 2 KiB minimum heap. It includes the code in RAM, the submitted index packet, file maps, DMA staging, VM and telemetry. This is a link budget. The bench harness has A's RP2040 identity and wiring. Never deploy this image to a different target.

| Build | Instrument bytes including PCM | Internal PCM | Reserved SRAM | Remaining before other modules |
|---|---:|---:|---:|---:|
| RP2040 · 264 KiB | 123,852 | 112 KiB | 232,388 B | 37,948 B |
| RP2350 Arm · 520 KiB | 239,884 | 224 KiB | 342,536 B | 189,944 B |

The [host model](model.cpp) runs the actual sampler, region selection, pitch, envelopes, cache, program changes and two VM inserts. It reads the same private index and substitutes deterministic bytes at each file-relative address. It uses no private samples. The event clock ticks at 48 kHz. Simulated storage completion gates publication of whole pages. It measures **data availability only**. Rendering itself takes zero simulated time. The nominal 150 MHz M33, DMA, flash competition, actual PSRAM bus and deadlines still need measurement.

The 112-page configuration uses 48 rolling pages in internal SRAM. A [bounded secondary cache](store.hpp) adds 4,032 slots and a hash directory, **8,346,376 bytes** including metadata. Discard it on rebind. Preload the portion after the SRAM attack through 200 ms of each region plus all loop windows. This pins 1,407 slots. Keep 2,625 slots for streamed tails with least-recently-used replacement. The audio path sees only internal pages. A second pass starts with empty internal rolling pages and retains the external cache. A partial read is never committed.

### What more memory buys

The [model CSV](results/model.csv) compares 22 score and trace combinations, six layouts, four service assumptions and two passes. This slice uses an extra 250 µs per live SD miss and 60 µs per external copy. These are sensitivity tests. External preloading costs about 1.76–1.79 seconds on top of integrity checks under these assumptions.

| First pass | Internal only, gap blocks | With PSRAM, gap blocks | SD requests with PSRAM | SD requests on repeat |
|---|---:|---:|---:|---:|
| Four looped keys, 8 s | 0 | 0 | 433 | 0 |
| Stereo piano, six keys | 10 | 0 | 1,618 | 0 |
| Stereo piano, eight keys | 26 | 0 | 1,984 | 0 |
| Loose WAVs, three keys | 0 | 0 | 2,148 | 0 |
| Loose WAVs, four keys | 2,664 | 2,630 | 2,698 | 2,698 |

Eight piano keys here use 16 voices. No RP2350 compute claim follows. For four loose WAVs the first gap moved from block 245 to 349, then the working set saturated the cache. With 250 µs copy time the first gap moved to 209. At zero extra miss cost, 60 µs copies passed this four-WAV case. R13's eight-stream storage headline alone cannot size a live sampler.

A 30,447 µs driver interval appeared during the first **post-run source scan**. The driver includes command and host-side processing time. It does not isolate a card-internal stall. Replacing the 65th live miss in each pass with a service of at least that duration is a separate sensitivity test. Three WAVs now miss at block 93 internally and block 237 with PSRAM. Eight stereo-piano keys miss at block 228 with PSRAM. The four looped keys still pass. Protect imminent read-ahead even with external memory.

### R13 replay details

[replay.sh](replay.sh) retrieves the committed files from `labs/object-store` at `f1aa73505295`, checks the trace digest and regenerates the original latency and buffer tables in a separate build directory. Both match byte for byte. All 10,240 timings are in microseconds per 2 KiB read. The original matrix assumes continuous consumption with no rendering. At 48 kHz, stereo PCM16, 1× and 8 KiB per stream, it passes eight streams. At 2× it passes four.

The second replay feeds these timings into the sampler in request order within each source and stream-count group, cycling after 1,024 requests. Stream count 0 is the random-access group. The mixed piece is run against both random groups. Other scores use a fixed comparable trace per row. `streams` identifies that trace, independently of `peak`. Each profile starts at request 0. Pass two continues the sequence. Preparation uses its own cursor. The model conservatively charges the full recorded service for short reads and adds 250 µs if a fifth sector is needed. It adds 0, 250 or 600 µs per active miss and models 60 or 250 µs for either an external hit or filling the external slot on a miss. `busy_us` includes the full cost of a final in-flight request. Real A's separate measurements include concurrent rendering and the actual transfer lengths.

## Reproduce offline

From `labs/dsp-vm` with the [sampler prerequisites](../README.md), Pico SDK and Arm GCC, use the commands below. Set `R13` to a directory inside the linked Object Store checkout if its location differs. No command in this section opens a device.

```sh
bash sampler/build.sh
bash sampler/check.sh
bash sampler/r14/build.sh pico
bash sampler/r14/build.sh pico2
bash sampler/r14/replay.sh
python3 -B sampler/r14/evidence.py
```

The public check replays R13, tests every byte alignment on PCM16 and PCM24 mono and stereo, checks bounded LRU replacement and validates the saved evidence. Only a holder of the two private R12 indexes can rerun the region-driven model. With those indexes in the ignored `build-sampler` directory, `SANITIZE=1 bash sampler/r14/replay.sh --private` also compares all model rows to the saved CSV. Never upload the indexes or sound files.

### How to read the measurements

- [Board CSV](results/rp2040.csv) contains all takes, including failures and untimed references. The `session` build is commit `48fc4e268c4a`. The `aligned` build can also run the original grid with `split=0`. `share` merges identical source starts. `wet` enables Ember. `rolling` counts internal 2 KiB slots. `arm_prefix` is nominal source duration in µs. `arm_us` and `arm_sectors` cover preparation. `arm_bytes` is PCM retained. `regions` counts distinct region IDs observed after rendering.
- Times `first`, `max`, `jitter` and `longest` are microseconds to first PCM, peak callback, largest start delay and slowest completed live fetch respectively. `pcmBlock`, `at`, `firstLate` and `wrap` are one-based first nonzero PCM, source starvation, late deadline and detected position wrap. Zero means absent. `wrapped` counts voice slots observed wrapping. `later` counts refills completed in the second half. `pcm` is the accumulated digital stereo CRC32. The untimed reference keeps the same attacks and renderer and waits for independent file seeks for the rolling pages. Time fields there do not represent real-time performance.
- [Safety log](results/handback.txt) records both sessions. Only A was temporarily booted from verified SRAM. FatFs was built read-only. A checked CID, status, inventory and all fingerprints before activation and rechecked the source fingerprints after rendering. Each session compared 381 direct file ranges with independent FatFs reads. No library names, private identifiers for media, sample bytes or physical sector addresses are in the fixtures.

The final handback was verified at 00:28:04 UTC on 20 December 2026. All three original 49,152-byte images matched `01604f693d9d`, heartbeats advanced, GP18–20 and PIO were idle, the probe was deselected and UART bridges were off. No flash or SD writes, physical sound, USB audio or microphone use.

The [operator](operator_r14.py) is a record of an attended assignment with an expiring guard. Reuse requires a new exclusive assignment, current wiring and power checks, a reviewed image and a new guard. It accepts one piece at a time. For example, `stereo 3 3000 17` means three keys for 3,000 blocks with 17 rolling pages, shared attacks, Ember and the short first refill. The measured result was zero missing samples and checksum `49c5998e`. `finish` rechecks every source, resets A to unchanged flash and verifies A, B and C. An interruption skips further work and runs the same handback. No other board receives the experiment.
