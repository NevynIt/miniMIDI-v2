# R13 · How many reads can A sustain?

**Eight independent stereo 16-bit streams at 48 kHz and 1× fit the measured read budget with 8 KiB per stream.** At 2×, four fit and eight fail. These are the largest passing counts among 1, 2, 4 and 8. The card served one request at a time. A measured the I/O, then an offline consumer replayed those timings. No physical playback or recording took place.

| Bytes per stereo frame | 0.5× | 1× | 2× |
|---|---:|---:|---:|
| 4 (16-bit) | 8 | 8 | 4 |
| 6 (packed 24-bit) | 8 | 4 | 2 |

Both traces passed at the counts shown. Format here specifies consumption, independent of the file that supplied the timings. Each stream has one linear cursor. Layered notes, separate left and right regions, loop misses, unaligned reads and rendering can require more work.

## RP2040 measurements

A ran at 125 MHz from SRAM, SPI1 at 20,833,333 Hz, CRC16 checked via DMA. CID matched the private R12 inventory, CMD13 status 0, SDHC, 61,952,000 sectors of 512 bytes, FAT32. Re-listed the two selected files and matched sizes and RIFF types (sfbk and WAVE). FatFs fast seek built fresh maps of seven runs and one run respectively. No full-library hash check. The firmware uses read-only FatFs, FA_READ and R12's restricted command set. No storage writes, writable mounts, flash changes, USB audio, local sound or microphones. See [final verification](handback.txt).

Each cell below covers 1,024 back-to-back aligned 2 KiB reads. Times in microseconds include mapped seek, read and CMD12 completion. Directory lookups, map construction, UART reporting and the consumer are outside the timer. Each batch required exactly 4,096 data sectors. All 10,240 timed reads passed with zero reported driver failures. A separate 12.5 MHz sequential pilot is excluded (1,024 pages, peak 7,684 µs).

| Access | SF2 p50 / p95 / p99 / max | WAV p50 / p95 / p99 / max |
|---|---|---|
| Sequential | 1107 / 1150 / 1162 / 7037 | 1103 / 1148 / 1161 / 1162 |
| 2 cursors | 1106 / 1150 / 1162 / 1597 | 1102 / 1148 / 1162 / 1588 |
| 4 cursors | 1106 / 1150 / 1162 / 1164 | 1100 / 1148 / 1159 / 1162 |
| 8 cursors | 1105 / 1151 / 1162 / 1601 | 1100 / 1148 / 1162 / 6902 |
| Random within 32 KiB | 1116 / 1161 / 1170 / 4872 | 1102 / 1148 / 1157 / 6825 |

[Latency summary](latency.csv) uses nearest ranks. Eight pages exceeded 2 ms. Observed payload rates were 1.818–1.853 MB/s rounded, decimal. Short runs on one card cannot bound rare stalls. Cursors shared one open file per batch, with no claim that these windows crossed extent boundaries.

## Offline replay

From labs/object-store/r13 run

```sh
python3 -B replay.py
python3 -B test_replay.py
```

[trace.csv](trace.csv) holds ordered microseconds per request. Group by source and streams, preserve zero-based request order and use us as the service duration. For N positive, request i goes to cursor i modulo N at file page 32 + 512 × (i modulo N) + floor(i/N). N=0 is seek-only, pages 32–47 chosen by the seeded generator in main.cpp. No private paths, physical addresses, card identifier or sample content are needed.

[buffers.csv](buffers.csv) reports all 240 combinations. Start full, consume continuously at 48,000 × bytes per frame × pitch per second per stream. Wait for one page of room on the next cursor, then issue the read. All streams drain until completion. Empty streams pause consumption until refilled. Count each positive-duration starvation episode once per stream. Missing time sums across streams. Minimum occupancy is the lowest individual fill in bytes rounded down, average is time-weighted across streams. Stop at the final completion. This assumes unchanged service times across idle gaps and no concurrent CPU cost. Check mean_supply_ok as well as underruns because a long prefill can hide overload.

- At 8 × 1× stereo 16-bit, demand is 1,536,000 B/s. With 8 KiB each, SF2 and WAV minima were 4,368 and 3,284 bytes, means 6,217 and 6,165. Neither starved. At 4 KiB each WAV starved four times for 9,975 aggregate µs. Even a single 2× stream starved twice on SF2 at 4 KiB.
- At 8 × 2× stereo 16-bit, demand is 3,072,000 B/s. With 8 KiB each both first ran dry at 32 ms, with 1,001 and 1,000 episodes respectively.
- Allowing 200 µs extra serial work per page still passed 8 × 1× stereo 16-bit. At 250 µs SF2 had 45 underruns and WAV 236. Treat eight as a storage result. R12 at DSP-VM 49f5c3a measured different workloads. Its sampler/tests/page-us.txt gives 1.409 MB/s over 152 pages, below this demand. Its tests/usb.csv includes actual renderer load and layer retirement. Keep the 800 kB/s sampler budget conservative until integrated load is measured.

## Memory and reproduction

The measured no-flash fixture used 30,640 text, 1,200 data and 29,444 BSS bytes per arm-none-eabi-size. It reused a single staging buffer. The modeled eight 8 KiB queues would add 64 KiB within RP2040's 264 KiB. RP2350 is capacity-only here. Eight 32 KiB queues would take 256 of 520 KiB internal. Eight 1 MiB queues consume the entire planned 8 MiB PSRAM before reservations. Even the overloaded WAV 2× case ends with at least 863,619 bytes per queue in that short model. The deficit continues. Keep near-term blocks internal. External memory latency, bus contention, flash execution and M33 performance remain unmeasured.

To build offline with PICO_SDK_PATH set, point R12 at the local DSP-VM sampler/pico directory from 49f5c3a with its sibling Labs tree intact.

```sh
cmake -G Ninja -B /tmp/r13-build -DR12="$R12" -DPICO_BOARD=pico -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/r13-build
```

The r12 name preserves compatibility with that revision's guarded SRAM runner. The timing image SHA-256 was 522290b19dbedc232c4135bbd364936a82ef676c6cb7381d48732a6340ec1b8e. The assigned session used the runner's UID and flash checks and watchdog return, with independent R23-style operator and handback checks. The protocol used card, ls, bind, then run with the cursor count, returning 1,024 durations after each batch. No auto-runner is included. Physical reuse needs a fresh assignment and verified bench. The original miniMIDI mod_config flash record lifecycle is outside this read-only experiment.
