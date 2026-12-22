# R138 · One file service on the standalone PiZero

[Open File API](https://ai.dweomyr.it/minimidi/object-store/#media) · [Client and workload](API.md) · [PiZero integration](pi/README.md) · [All measured operations](results/summary.csv) · [Physical logs without device identities](results/board.txt)

**One 48 kHz stereo 24-bit stream passed on the actual card with 16 KiB prefetched.** The 4 KiB tests both ran dry. A renderer serviced between SPI sectors alone can stall for over 32 ms. Service it during the SD data-token wait too. Keep sampling on the consumer side of a buffer. Use full preload for random-access material that cannot sustain its measured demand, or where the cost of the longest plausible stall exceeds available buffering.

## What was measured

The Waveshare RP2040-PiZero ran at 125 MHz. Its native full-speed USB carried serial and MIDI only. The card used SPI0 mode 0, initialization requested at 300 kHz and transfers at 20,833,333 Hz. SDHC block addressing, 512-byte sectors, MBR FAT32, two FAT copies and 16 KiB clusters. All timings below come from the board’s microsecond clock. Serial queries and trace export occur between measured batches.

| Test | PiZero SD | Alpha on the black hub |
|---|---|---|
| Common C++ client on disposable images | FAT32 passed | FAT16 passed |
| Physical discovery, final read session | 8.750 ms | Pending R140 |
| Physical save through last close | 5.731203 s | Pending R140 |
| Physical read-only verification through last close | 2.215462 s | Pending R140 |
| R134 phrase from the files | CRC32 d0b8ddb6 | Same CRC in model only |
| Physical paced stereo | 3/3 complete at 16 KiB | Pending R140 |

The R103 USB experiment used a smaller bank, different client and board. Its times are excluded. Compare complete storage paths in R140. Keep the fixture, exact offsets, matched renderer and cache unchanged. Check USB flush support on that volume separately.

### Read traces

Two repetitions each, idle and with a cooperative three-oscillator digital job every millisecond. Rows pool both repetitions. Sequential results below start after fresh FatFs mounts, then repeat on the same handle. The card stayed powered. The two rates divide returned bytes by time in the file operations and by the entire interval between completions including the preceding checksum work. Median and nearest-rank p95 are in microseconds.

| Pattern | Load | Calls | API B/s | Including consumption B/s | Median | p95 | Max |
|---|---|---:|---:|---:|---:|---:|---:|
| 512 B first | idle | 256 | 494,499 | 463,281 | 457 | 537 | 29,906 |
| 512 B first | render | 256 | 484,252 | 453,298 | 465 | 495 | 31,957 |
| 2 KiB first | idle | 256 | 507,997 | 476,689 | 1,747 | 30,433 | 33,584 |
| 2 KiB first | render | 256 | 559,729 | 520,933 | 1,785.5 | 30,878 | 33,352 |
| 2 KiB rewind | idle | 256 | 509,195 | 478,034 | 1,747 | 30,503 | 31,609 |
| 2 KiB rewind | render | 256 | 559,557 | 521,229 | 1,784 | 30,473 | 33,821 |
| 8 KiB first | idle | 64 | 514,125 | 482,953 | 10,381 | 37,035 | 38,406 |
| 8 KiB first | render | 64 | 577,103 | 536,988 | 7,149.5 | 35,957 | 36,497 |
| Random 2 KiB | idle | 128 | 443,379 | 419,247 | 2,471.5 | 31,190 | 34,178 |
| Random 2 KiB | render | 128 | 291,401 | 280,527 | 2,592 | 32,846 | 34,470 |
| Four cursors | idle | 256 | 547,011 | 510,851 | 1,735.5 | 30,504 | 31,873 |
| Four cursors | render | 256 | 439,488 | 415,116 | 1,799 | 31,836 | 34,372 |

Four cursors share the aggregate rate. Two full streams require 576,000 B/s, above the measured sequential rate including consumption. The loaded random case also fell below one stream’s 288,000 B/s. These are short trials on one card. Stalls varied between passes, so the rate difference between idle and render cannot establish a speedup.

[Final trace](results/sd.csv) has 3,244 rows and zero API errors. With rendering on, 6,340,988 µs of 6,385,261 µs fell in block callbacks, including device polling. The 44,273 µs remainder includes FatFs, path checks, file API and timing overhead. It is an upper bound on the wrapper cost. Loaded mount took 1.247–8.872 ms across 12 batches. Opening the WAV took 1.278–1.632 ms across 18 handles. The two first-byte reads took 549 and 575 µs. Directory step median was 166 µs. See [summary](results/summary.csv) for paging, stat, absolute seeks, unaligned reads, tail, EOF and every close.

The [initial driver](results/baseline.csv) had 3,501 missed foreground deadlines and a 32,696 µs worst service gap under load. With service every 64 busy bytes while waiting for a data token, the [final driver](pi/sd.hpp) completed 6,818 loaded jobs with zero misses. The worst gap was 1,101 µs across all loaded batches and 474 µs in the five read batches. Different gaps can span different parts of a deadline. Neither run included USB audio or competing real MIDI traffic.

### Actual stream and estimated reserve

[The paced sink](paced.hpp) consumes 48 stereo frames per millisecond, counts underfilled blocks, substitutes silence and advances time. Each trial runs 5,462 blocks including a final 16-frame block. There is no physical audio or microphone. The ring contains only published bytes. Each refill is 2 KiB. See [all five trials](results/paced.csv).

| Ring | Prefill ms | Worst read ms | Empty blocks | Late blocks | CRC32 |
|---|---:|---:|---:|---:|---|
| 4 KiB | 6.516 | 7.531 | 2 | 0 | 5f5bf6e5 |
| 16 KiB | 17.710 | 7.607 | 0 | 0 | 5979a188 |
| 4 KiB | 6.492 | 33.445 | 3,062 | 0 | 21ed9c6c |
| 16 KiB | 17.883 | 5.746 | 0 | 0 | 5979a188 |
| 16 KiB after additional reads | 47.576 | 33.273 | 0 | 0 | 5979a188 |

The second 4 KiB run ended after 767 of 768 refills with 146,944 silent frames. The original host check rejected the incomplete transfer. The result is retained as a failure. Remaining 16 KiB tests ran in separate sessions. A met deadline does not guarantee sample availability. The low-water counter includes the final partial block, so its 96 bytes at the end cannot be used to size the buffer.

**Trace estimate.** At 288,000 B/s each 2 KiB page buys 7.111 ms. [report.py](report.py) replays each measured sequential 2 KiB span independently per pass and load. It starts full, reserves one page before a read, drains continuously and credits bytes only at completion. The maximum deficit was 9,817 bytes, plus a page in flight. Six pages (12 KiB) cover these traces in that model. The directly tested 16 KiB gives additional margin. No guarantee for future stalls, pitch changes, mixing or additional voices.

## File integrity and save

Before staging, Reed137 and the new reader each found three real stereo PCM 24-bit 48 kHz WAVs. The R134 walker and file API reread 2 KiB at data + 2,048 and compared every byte. They passed again after staging. No user sample bytes, filenames or identifying media records are included here.

The operator verified the exact board and card, sector zero, partition bounds, backup boot sector, mirrored FATs, clean flags, free clusters, FSInfo and unused root slot. This bounded audit is not a full filesystem check. The new **M8B39F4A** folder contains only the original Tide sample and preset. The single writer admitted one unused root entry, a contiguous set of previously free clusters, their FAT links and FSInfo counters only. No overwrite, erase, retry or repair. The count went from 1,580,632 to 1,580,533 free clusters, a 99-cluster allocation. Both mirrors and the FSInfo count agreed again after protected remount.

| New file | Bytes | CRC32 | Write calls | Sync | Close |
|---|---:|---|---:|---:|---:|
| TIDE.WAV | 1,573,376 | 1b8b55ca | 193 | 8.696 ms | 73 µs |
| Tide.dspreset | 180 | 21098d6d | 1 | 5.428 ms | 55 µs |

[WAV writes](results/save.csv) delivered 329,326 B/s, median 24.968 ms, p95 31.005 ms and worst 36.682 ms. The two files were generated once with playback stopped. The three barriers cover the directory and both files. The SPI driver used CRC-checked CMD24, waited for busy release and checked CMD13. CTRL_SYNC waits for ready and checks status. No independent card cache flush or power-failure durability is claimed. The [read-only verifier](results/verify.csv) compared every byte after a separate boot, aggregate CRC32 3dd9c870. Its WAV read calls delivered 1,230,556 B/s before comparison work. The longer repeated reads saw considerably more stalls.

The R134 sampler rendered C4 E4 G4 C5 from the saved preset, streaming 377 requests. Native SD and USB models, browser and PiZero matched 76,800 stereo PCM16LE frames at 48 kHz, CRC32 d0b8ddb6, peak 3,908. This separate identity check renders as fast as possible. The built-in Reed also matched its 36,000-sample R137 reference on real MIDI and cleared on note-off and CC120.

## RAM, reproduction and release

Files138 linked 107,124 bytes text and 133,932 bytes BSS with a 16 KiB stack reservation. Static sizes include the benchmark client 33,312 B (Store 1,368 B inside it), R134 phrase workspace 43,616 B, paced sink 16,456 B, audit 8,264 B and Reed buffer 24,000 B. These are link and object sizes. No measured stack high-water mark or PSRAM is assumed.

From labs/object-store/r138 on the shared clone, the following commands use only disposable files.

```sh
out=$(mktemp -d)
bash native.sh "$out/fixtures" > "$out/native.txt"
cmp results/fixtures.txt "$out/native.txt"
cmp "$out/fixtures/sd.pcm" "$out/fixtures/usb.pcm"
python3 report.py "$out/report"
cmp results/summary.csv "$out/report/summary.csv"
bash pi/build.sh "$out/read"
```

[The model](model.hpp) uses sparse FAT images with synthetic sector latencies. It exercises the real client and FatFs, without emulating the complete SPI or USB electrical stack. No media, mirror damage, existing name, path traversal, expiry, short sector failure, cancellation, full and interrupted save all passed [native tests](native.cpp). The interrupted case did not publish the preset. The browser build checks both models and the stereo render against native SHA-256 values.

R140 can use client 07bcd36aa7b5 unchanged with final PiZero handoff e39b2fb44d33. [Integration and recovery](pi/README.md). Files138 was left installed, silent, verified, USB serial reflashable and SD detached. Both clients closed at 00:59:01 UTC on 22 December 2026. No R9 access.
