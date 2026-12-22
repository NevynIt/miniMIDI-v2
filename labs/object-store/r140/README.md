# R140 · Prepare Tide and play from the black hub

[Try the comparison](https://ai.dweomyr.it/minimidi/object-store/#media) · [Build and commands](BUILD.md) · [Common client](../r138/API.md) · [Every operation](results/summary.csv) · [Every score](results/scores.csv) · [Prepare timings](results/prepare.txt)

## One service, two physical paths

The R138 client asked for the same bytes from both drives. The application owns the selected volume, browser, file handles and generation. A handle expires on detach or media change. Only the provider and board setup changed. Alpha runs [Stick](drive.hpp) on GP16/17 as the black hub's full-speed host. The native PC cable carries control only. GP10–13 and GP18–21 remain inputs. No SD, local or USB audio, microphones, PSRAM, network, external renderer or library export. Bravo and the idle sound card were present. There was no physical APC in the USB tree.

| Measurement | PiZero SD • R138 | Alpha USB • R140 |
|---|---:|---:|
| Chip and clock | RP2040 125 MHz | RP2350B 144 MHz |
| Transport | SPI0 20.833 MHz | PIO0 USB 12 Mbit/s through hub |
| Filesystem | FAT32, 16 KiB clusters | FAT16, 32 KiB clusters |
| Discovery | 8.750 ms | 2,252.605 ms to MSC mount |
| Metadata batch mount / open / first byte, median µs under load | 5,261 / 1,417 / 562 | 5,913 / 5,985.5 / 2,993 |
| One save through close | 5.731203 s | 27.688143 s |
| Protected reopen through verification | 2.215462 s | 4.060058 s |
| Loaded jobs, missed | 6,818, zero | 9,668, zero |
| Worst loaded service gap | 1,101 µs | 863 µs |
| Stereo phrase • 76,800 frames | d0b8ddb6 | d0b8ddb6 |

Alpha completed discovery of four configurations after 2.828 s. One earlier read-only test without the full R112 patches timed out without a hub or any drive operation. The final profiles used Adafruit 39947983, TinyUSB dae3f9a, the VIA descriptor fix, R112 receive sizing and ordinary bulk IN bursts on, with no ISO hook or attached ring. The preflight also used the original R103 read-only scanner at its original 120 MHz. Three SoundFont sample pages matched on reread. Those discovery and library reads are excluded from the matched workload.

Two passes idle and two with the same 48-frame digital job per millisecond ran 3,244 operations per drive. Exact matches include metadata, EOF, seed 0x138140, seeks, four cursors, lengths and bytes. Both use a shared 512-byte FatFs window. The USB provider stages at most 16 sectors in its own 8 KiB buffer. The extra layer keeps a late transfer away from a caller's memory. The following measurements pool the two loaded first passes. Each rate includes checksum work. Times are median / nearest-rank p95 / max in µs.

| Access | SD B/s | SD µs | USB B/s | USB µs |
|---|---:|---|---:|---|
| 512 B | 453,298 | 465 / 495 / 31,957 | 169,352 | 2,949 / 2,955 / 5,951 |
| 2 KiB | 520,933 | 1,786 / 30,878 / 33,352 | 333,102 | 5,788 / 7,778 / 10,781 |
| 8 KiB | 536,988 | 7,150 / 35,957 / 36,497 | 440,593 | 17,215 / 19,169 / 22,171 |
| Random 2 KiB | 280,527 | 2,592 / 32,846 / 34,470 | 335,220 | 5,803 / 5,809 / 9,001 |
| Four interleaved 2 KiB | 415,116 | 1,799 / 31,836 / 34,372 | 333,095 | 5,803 / 7,800 / 8,802 |

The two complete systems differ in CPU, link, driver and filesystem. USB had shorter outliers and slower sequential reads. For all loaded operations Alpha spent 9,318,677 of 9,349,898 µs in the block provider, PiZero 6,340,988 of 6,385,261. Subtraction includes FatFs, API and measurement overhead. Serial export occurred after each batch. See [USB timings](results/usb.csv), [save](results/save.csv), [verify](results/verify.csv) and [SD timings](../r138/results/sd.csv). The trace columns use board µs and byte offsets. The report checks all request tuples and groups idle, loaded, first read and rewind separately.

One packed 24-bit stereo stream at 48 kHz takes 288,000 B/s. The loaded 2 KiB results give 1.16× aggregate headroom on USB and 1.81× on SD. Four cursors share the rate. Both systems need preload for faster pitch or more streams than the bandwidth allows. A 2 KiB page lasts 7.11 ms. Fluid replay of each sequential trace with one outstanding page needed 3 pages on USB and 6 on SD including the in-flight slot. This is an estimate on those traces only.

The [real paced runs](results/paced.csv) used fresh 2 KiB refills and a 1 ms RAM sink. A 4 KiB ring starved for 68 and 66 blocks on USB and 2 and 3,062 on SD. A 16 KiB ring delivered all 262,144 frames on both systems three times each, with checksum 5979a188 and zero underruns or late blocks. The USB prefill took 59.8–60.1 ms. The 96-byte minimum includes the last partial block. The independent [four-key sampler](../r138/phrase.hpp) check was unpaced and serviced 377 pages. The real-time voice results below use dedicated score trials.

## Prepare and persistence

R138 e39b2fb44d33 supplied the unmodified client, workload, FAT guard and generator. R142 274649dc384f supplied the [bank lengths and CRCs](results/crc.txt), key map, conversion, [150 reference vectors](results/vectors.txt) and score. R139 4d5226ef6dd7 supplied the comparison rows and the sampler, cache and pitch specializations. R112 e8289ff0df80 supplied the burst profile. Each build extracts sources locally. No PC sample or preset files were copied onto the drive.

Alpha found two equal clean FAT16 copies and 6,177 free 32 KiB clusters. It reserved an unused root slot and a free contiguous extent. The first grant added only M8B39F4A with the 1,573,376-byte Tide WAV and 180-byte preset, leaving 6,126 clusters free. The second added only M142A140 with the prepared samples and presets, leaving 6,016. Both folders stay on the drive. The writer restricts FAT changes to the reserved chain, directory changes to a single new root entry and data writes to the declared new extent. Exports and playback remain stopped. Each operation uses create-new, sync and close. A read-only reopen verifies the original and the generated data. Each complete bank must pass all checks before the score can start. Issuing the same write again fails the fresh-directory check. Use open to reuse the complete set.

The R133 exact-length guard checks the CBW, data and CSW transfers on a private TinyUSB copy. The driver additionally checks the device, signature, tag, status and residue. A questionable write, timeout or lost session latches the provider off. Do not retry. End host service, recover transport, re-identify, inspect read-only and seek a new grant before any further write. CTRL_SYNC waits for command completion and TEST UNIT READY. The stick has no proven SYNCHRONIZE CACHE support. Protected rereads demonstrate accessibility, without proving power-loss durability. Disposable images covered short reads, duplicate names, full or absent media, stale generations, cancellation, short writes, interrupted sets and mismatched FATs. [Transport mocks](faults.cpp) check refusal, timeout, detach, malformed signature, failed status, residue, tag mismatch and wrong device. Each accepts no new command after the fault, even with a late completion. No induced faults on physical media.

| Prepare • matched Tide | PiZero SD | Alpha USB |
|---|---:|---:|
| Source read across eight bounded passes | 12,582,912 B | 12,582,912 B |
| Output, eight WAVs and five presets | 3,182,183 B | 3,182,183 B |
| Reserved with cluster rounding | 3,391,488 B | 3,604,480 B |
| Conversion through sync | 61.156545 s | 124.284945 s |
| Original and all outputs, protected reread | 4.502864 s | 14.108039 s |
| FAT recheck | 15.219389 s | 0.616466 s |
| Additional linked flash / static RAM | 19,496 / 8,420 B | 18,136 / 11,032 B |

[Progress](results/prepare.txt) spans conversion and verification. The worst measured gap between USB service polls during conversion was 884 µs. During verification the cumulative gap reached 3,024 µs, including transition overhead. The 5,716-byte work buffer is inside the 5,864-byte Card already used for verification. The bank guard adds 8,264 bytes. The outputs total 2.02× the source size, or 3.02× with the original retained. Only the matched Tide adapter has a write grant. Library playback is read-only. General selected-instrument conversion was outside this fixed manifest.

The [flash-linked builds](results/link.txt) include code, data initializers and tables. The same player linked at 134,672 B read-only, 138,576 B retaining FAT and USB writers, and 152,808 B with Prepare and its safeguards. Static RAM through BSS was 264,676 / 264,740 / 275,708 B. A player already paying for the writer would add **14,232 flash and 10,968 static RAM bytes**. This differs from R142's isolated RP2350 converter increment of 13,108 / 5,864 B.

Hardware ran the SRAM images only. Stack paint counts the observed maximum after initialization. The 8 KiB second-core stack already occupies static RAM. Alpha's save peaked at 223,044 B and the API read image at 243,944 B including code. The Prepare image occupied 398,656 B through BSS plus 1,600 B of stack during conversion and verification, or **400,256 B**. Through its first protected score the peak was 400,632 B. These are measurements of the test paths, excluding any earlier startup peak. R138's read build had 133,932 B BSS and a 16 KiB stack reservation on PiZero. R139 reported 234,988 B with stack for its on-card Prepare.

## What sounded digitally

[Alpha runs](results/usb-scores.csv) · [PiZero runs](results/sd-scores.csv) · [Bravo traffic](results/hub.csv)

Each trial primes a fresh R134 compact slot. Pages are 2,048 bytes. Stock exposes 8 pages with 5 rolling and 3 pinned. Tuned exposes 64 with 16 rolling and 48 pinned, up to five handles and look-ahead capped at six pages. R134 can move more pages into the start if a complete sample fits. The backing arena always reserves 128 KiB. Alpha core 0 owns USB, FatFs and the one outstanding page request. Core 1 runs the 48-frame mixer and score. This swaps the roles from the SPI board to keep all USB host work on the timer core. One score clock advances at 48 kHz regardless of disk service.

R142 sends notes 60, 72, 84, 55, 67, 79, 63 and 77 at velocity 32 in that order. Each note has one layer and an independent playback cursor. A four-second take uses simultaneous attacks or 73 ms spacing. Pedal goes down at 300 ms, releases at 3,210 ms, then Panic at 3,880 ms. The shared case uses keys 48 upwards. The split case crosses ten boundaries with overlap. Every row must match its whole 192,000-frame stereo CRC, attack count and peak concurrency, with a nonzero level, no late block, dropout, starvation, silence while active, stealing, clipping, outstanding hold or trailing voice. The first eight reference chords all change when another note is added. Only three clean repeats qualify at a reported boundary. Larger counts after the first failure are unproven.

| Simultaneous notes | SD 16 KiB | USB 16 KiB | SD 128 KiB | USB 128 KiB |
|---|---:|---:|---:|---:|
| Tide, stereo 48 kHz PCM24 | 1 | 1 | 1 | 1 |
| Straight, stereo PCM16 | 1 | 1 | 2 | 1 |
| Octaves, stereo roots 60/72/84 | 1 | 0 | 2 | 1 |
| Dense, stereo plus roots 66/78 | 1 | 0 | 4 | 1 |
| Small, mono 12 kHz | 2 | 2 | 5 | 7 |
| Loop, resident mono sustain | 5 | ≥8 | 5 | ≥8 |

Zero means even the one-note case starved. The three compact Octaves trials each starved for 10 blocks, Dense for 22. Dividing the pinned starts among more zones left too little time for the first page. With 128 KiB both played one note cleanly. The second full-rate note outran the USB refill path. The ten-key split take passed on Octaves, Dense, Small and Loop on both boards. The unprepared top notes and straight conversion starved on both. More pitch copies helped with successive high notes, without guaranteeing another simultaneous stream.

**R110 recommendation.** Begin with Small at five notes or Loop resident. Prime before accepting a new note, keep the old patch available until Ready, and defer competing reads and writes. Reserve 128 KiB for the cache before promising the larger counts. Use one Dense voice for full-width stereo. All those settings passed three times during the Bravo trials. Recheck the combined travel image before promising these counts with other effects or USB audio.

In 18 separate mixed trials Alpha played the same deterministic scores while Bravo ran eight bars at 5× speed over its two USB MIDI cables. The USB events competed with the player and were checked and answered independently. They did not alter the reference score. Each take delivered 192 out of 192 acknowledgements plus 200 complete 55-lamp repaints. No wrong replies, incomplete panels or held keys. Across the trials Bravo received 3,456 valid replies and 198,000 lamp messages. Maximum round trip 3,989 µs. No sound-card streaming or physical key proof.

Seven Small notes passed 3/3 with traffic. Five ran beyond their pinned starts across three source files, with 152,576 B fetched after note-on. Refill p95 reached 6.325 ms and worst 19.268 ms. The worst 48-frame block was 494 µs. Render plus scheduling took at most 24.93% of core 1. Host frames consumed at most 9.96% of core 0. Page service occupied at most 12.03% of elapsed time including waits and interrupts, so these percentages cannot be added. Eight Small notes starved all three times with traffic and all three without it. Loop reached the eight-voice software cap with zero file reads after note-on. It demonstrates resident reuse only.

Spacing attacks by 73 ms let Small reach eight notes on both systems. On Alpha the eight-note score passed all three unloaded and three mixed trials, with five voices beyond the pinned starts. Dense still sustained one staggered note on Alpha. The successful staggered Small run and failed simultaneous one at the same note count illustrate the cost of coincident refills.

The score player used 369,480 B in SRAM including the loaded program and second-core stack. The measured main stack reached 1,904 B, giving a 371,384 B peak on this path. The second-core high-water mark was 1,432 B inside its reserved array.

The lower shared-sample chords passed at 2 / 3 / 3 / 3 / 7 notes on USB for Tide, Straight, Octaves, Dense and Small. PiZero reached 4 / 4 / 4 / 5 / 5 respectively. Seven shared Small cursors drew just 25,600 new bytes from a single file compared with 152,576 B for seven spread notes. Over **192 matched Alpha trials**, 130 passed. All 192 met the 1 ms mix deadline with a worst block of 557 µs. No clipping, steals, dropped triggers or stuck notes were observed. Failed simultaneous chords ran out of sample data. The [comparison table](results/scores.csv) includes all 184 earlier R139 SD trials separately. The one confirmation score immediately following Prepare is excluded from the count.

## Privacy and handback

An additional protected library check selected a mapped key locally in an existing SoundFont. It produced one nonzero digital voice, read 224,054 sample bytes after attack, released with no remaining keys or voices, and had no starvation or late blocks. It used the library build's separate four-second test with key-up, pedal release and Panic. No recording, source path, patch name, sample data or identifying metadata is published. Only generated Tide is available in the preview.

Released 22 December 2026 at 03:21:29 UTC, 04:21:29 Rome. The application returned from SRAM to R133A rev3 at 144 MHz. CDC BOOTSEL and the exact ROM identity were checked through the targeted loads. Alpha was in Panic with the host off, alt zero, mute on, no tail, and both SD and local audio enables clear. Bravo R102B stopped and cleared. Probe Hub idle, no pending work, slot zero, bridges off, SWD deselected and OE and pull masks zero. Charlie, Delta and the standalone PiZero were untouched. No backup or firmware replacement. Only R140's two authorized new folders remain on the stick. The real APC, audio transport, power-cycle durability, arbitrary library conversion and an integrated travel show are outside these results.
