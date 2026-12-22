# R112 · Eight bars, one hub

[Play the matching render](https://ai.dweomyr.it/minimidi/usb-descriptors/#hub) · [Player handoff](PLAYER.md) · [R140 read times](#r140--storage-only) · [All 38 runs](results/runs.csv) · [Release](results/release.txt)

**Preload the samples before Play.** At 144 MHz Alpha sent the full R105 performance, received mono packets and returned every Bravo message. The Adafruit bulk burst reduced 2 KiB reads from 34 ms to 6 ms. Keeping those reads running during the performance cost another 27.61 percentage points of core 0 inside the host frame routine.

| Eight bars with Bravo | USB frame mean / peak | Core 1 mean | Note p95 / max | Lamp reply p95 / max | Other lamps |
|---|---:|---:|---:|---:|---:|
| MIDI alone | 6.96% / 99 µs | idle | 955 / 1,045 | 2,107 / 2,961 | 70,455 |
| Mono IN | 15.73% / 187 µs | idle | 913 / 964 | 2,906 / 2,980 | 70,895 |
| Stereo OUT | 21.78% / 255 µs | 63.59% | 1,001 / 1,028 | 2,228 / 2,967 | 71,115 |
| Duplex, resident bank | 30.46% / 344 µs | 63.55% | 892 / 1,020 | 2,037 / 2,986 | 71,060 |
| Duplex, 2 KiB burst off | 34.82% / 397 µs | 63.57% | 947 / 1,043 | 2,609 / 3,047 | 71,005 |
| Duplex, 2 KiB burst on | 62.43% / 874 µs | 63.47% | 878 / 987 | 2,264 / 2,998 | 71,005 |
| Duplex, 32 KiB scattered, faster lights | 77.46% / 871 µs | 63.41% | 553 / 587 | 2,436 / 2,554 | 120,065 |

All delays are µs. The rows use Adafruit with bursts enabled except the explicit off row. Note transfer covers 48 cable-0 key attacks, measured from write submission to device IN completion on Bravo. Lamp reply covers all 192 events through the matching cable-1 reply. Percentiles use nearest rank. Alpha separately measured host completion to dispatch. No subtraction across boards, no key-to-ear claim. Single takes have different USB frame phases. A lower p95 on one busy run does not establish a speedup.

Across the 38 timed runs, all 7,104 event replies and 1,115,620 additional lamp messages matched. There were no stuck keys, missed releases or mismatched bytes among 37,676,032 bytes read. These totals exclude the separate startup and Panic checks.

## What reached the wire

- The [live tree](results/discovery.txt) matched R131 and R102. Black VIA 2109:2822, full speed. Port 1 held the verified R103 stick, port 2 the 001f:0b21 card and port 3 Bravo f00d:0096. Bravo emulated two APC cables. No physical APC gestures or physical lamps were measured.
- [R102](../r102/README.md) supplied the eight-bar replay, pedal, held triad, rolls, knobs, four kick strengths and 55-address repaint. Alpha tracked those events and sent responses while its independent R105 score produced the audio. The tests isolate transport contention. They do not measure changing the instrument with Bravo's keys.
- Both UAC1 alt 1 interfaces were selected and read back. EP03 advertises 384 B and EP83 208 B per frame. The only advertised format was 48 kHz PCM16. We used 192 B stereo OUT and normally 96 B mono IN every millisecond. [Cold starts](results/starts.txt) began with digital zero, then 50 left and 50 right packets separated by 50 zero packets. Each channel had 2,400 nonzero samples at ±32. Combined marker digest `3b27916f`.
- Core 1 ran the R105 fixed-point player, its 16,252-byte flash bank and the real Halo104 reply over GP2/3. Delta answered D5, A5, F5, D5, with four releases and no fault. Turnaround in the matched Adafruit takes was 672 sample frames (14 ms). All eight pre-gain stereo CRC32 values matched the R105 reference at `64061fdd9210:labs/apc-emulator/r105/results.json`, including the bar with Delta. The whole score was `cdca5ba3`. The output stage divided by 128, peaking at 110 of 32,768.
- Nine complete renditions each sent 16,000 music packets. The hash of the ordered USB payload CRC16 values was `f4ced78e`, with 713,467 nonzero left and 707,856 nonzero right samples. [An independent software render](reference.sh) produced the same figures. [The encoder check](codec.py) matched all 20,000 packets against the widened original bit loop.
- The PIO path waited for TX DMA and end-of-packet. Isochronous OUT has no receiving-device ACK. The jacks remained empty. There was no analog check, host monitoring, mic recording or input-to-output path. Only aggregate lengths, validity and timing survived input handling. The page uses a local render made from the score.
- In the 38 timed runs there were 246,923 serviced audio frames across modes, 214,377 OUT and 181,839 CRC-valid IN packets. Five IN packets in one startup were empty. Other independent cold probes saw up to five initially empty packets. No continuing short/long pattern. Warm for at least 10 ms before using mono input. Measured starts were 997–1,003 µs apart. First-to-last elapsed time differed by at most 2 µs from the expected SOF interval count. This uses Alpha's clock and gives no independent measurement of DAC oscillator drift.

## R140 · Storage only

Drive 8644:800b, one LUN, 3,915,776 sectors of 512 bytes. R103 configuration CRC, serial hash, FAT16 geometry, index, length and bank CRC matched before measured reads. [The reader](storage.hpp) uses only mapped complete sectors of `miniMIDI/NIGHT8/BANK.BIN` (64,648 bytes, CRC32 `bf5ab681`). It compares every returned byte with the immutable preload. Read-only FatFs, no SCSI write entry point, no SD. The first preload verified the bank but rejected its sector map because FatFs cleared the type on unmount. Moving the geometry check before unmount fixed admission.

| 2 KiB sequential READ(10) | Completed | Matching bytes | Span µs | Min / mean / max µs | KiB/s |
|---|---:|---:|---:|---:|---:|
| R102 stack, 120 MHz | 61 | 124,928 | 2,074,021 | 33,941 / 33,948 / 33,995 | 58.82 |
| R102 stack, 144 MHz | 61 | 124,928 | 2,073,119 | 33,100 / 33,942 / 33,962 | 58.85 |
| Adafruit off, 144 MHz | 61 | 124,928 | 2,073,190 | 33,174 / 33,946 / 33,965 | 58.85 |
| Adafruit on, 144 MHz | 341 | 698,368 | 2,045,568 | 5,547 / 5,958 / 5,972 | 333.40 |

Each window admitted reads for 2.04 s, then drained the last one. Span runs from the first request window through the last status callback, including intervening verification. The final compare follows the last callback. Command time runs from read submission through successful CSW. p95 was below 34 ms off and 6 ms on. Other devices stayed connected and idle. The full preload including filesystem work fell from 1,268,130 to 296,043 µs. These are repeated reads on this drive, without a cache flush or a write benchmark.

## What changed in the driver

| Layer | Evidence and consequence |
|---|---|
| Baseline | R102 `08b9bf3bc450`, Pico-PIO-USB `b186e36`, TinyUSB `dae3f9a`, VIA descriptor fix. A single ordinary bulk IN visit per millisecond yields 32 data packets plus command and status for 2 KiB. More CPU alone left the read time unchanged. |
| [Adafruit 39947983](https://github.com/adafruit/Pico-PIO-USB/blob/399479837efcc835a807a9d25c0e86a5b93ef5b8/src/pio_usb_host.c#L641-L665) | Built twice with `PIO_USB_HOST_BULK_STREAM=1`, no attached ring. Only `PIO_USB_HOST_BULK_IN_BURST` changed in the transaction path. After the ordinary pass, up to 15 extra full-speed bulk IN transactions start before 800 µs. A started transfer can finish later. This affects ordinary bulk IN, including eligible MIDI. The mixed 2 KiB windows delivered 974,848 and 5,525,504 matching bytes. |
| [Upstream 619cbf2d](https://github.com/sekigon-gonnoc/Pico-PIO-USB/blob/619cbf2d22bb07fe57a8c728c0a3d17b055db9d3/src/pio_usb_host.c#L649-L656) | Source check. It supports ISO IN and explicitly declines ISO OUT when enabled. The ordinary endpoint loop still makes one bulk visit. |
| [TinyUSB 0c7b611b audio](https://github.com/hathach/tinyusb/blob/0c7b611b78cecaf8a5aeb61d898b93847a62157b/src/class/audio/audio_host.c), [root parking](https://github.com/hathach/tinyusb/blob/0c7b611b78cecaf8a5aeb61d898b93847a62157b/src/portable/raspberrypi/pio_usb/hcd_pio_usb.c#L41-L56), [MSC recovery](https://github.com/hathach/tinyusb/blob/0c7b611b78cecaf8a5aeb61d898b93847a62157b/src/class/msc/msc_host.c#L361-L439) | Source check only. Useful follow-up for class management, restarting the root and failed BOT commands. The hardware comparison kept TinyUSB fixed. |
| [R112 playback](iso.inc) | Custom slot immediately after SOF, before bulk. DATA0, CRC16 and bit stuffing. [Private changes](adapt.py) widen the reference encoder's output index and length, accommodate larger input, and skip ACK on ISO. The faster nibble encoder is identical in both Adafruit runs. The Adafruit fork owns the bulk scheduling. R112 owns the audio slot. |

## When the queue ran dry

| Playback path | First empty queue | Worst render + encode | Blocks ≥1 ms |
|---|---:|---:|---:|
| 120 MHz bit loop, repeated | After 2,067 packets both times | 1,386 µs | 141 before mute |
| 144 MHz bit loop | None | 1,156 µs | 58 |
| 144 MHz nibble encoder, matched 2 KiB burst on | None | 1,076 µs | 2 |

The failure was in production of music. SOF, zero substitution and USB transfers continued. At 144 MHz the 16-block queue absorbed the peaks. The raw minimum depth includes draining the last packet. It cannot certify 16 ms of unused margin. Queue lead also costs live latency.

Alpha used PIO0 SM0–2, DMA7 and **all 32 instruction words** (TX 5, NRZI 10, edge detector 17). SM3 alone cannot fit another program. Nine of 32 ordinary endpoint slots were used plus the dedicated ISO pair. No DMA faults were reported. DMA occupancy outside those transfers was not instrumented. The largest diagnostic had 521,112 bytes of text, data and BSS combined. The linker left 7,268 bytes from `0x2007e39c` to the main SRAM limit plus the separately allocated scratch stacks. Reuse the player and drop test buffers before adding a UI.

Core 0 figures cover the host frame routine only. They exclude foreground service, other interrupts and the time between calls. Under 32 KiB reads and faster lights the frame routine alone consumed 77.46%. Core 1 times include the player, meters, reference checks and packet encoding. Across the 38 steady windows no host pass exceeded 1 ms and the foreground missed no scheduled ticks. Control setup and close were timed separately. Blocking alternate changes can skip up to 18 foreground ticks per duplex open/close in these short checks. Make those changes outside playback.

## Read and lamp limits

At eight times tempo, both audio directions active with digital zero OUT, one 55-lamp repaint requested every 12 ms and 192 events per pass, every completed byte matched. The pair of columns below is sequential / scattered. The verified bank supplies 126 complete sectors. Sequential runs wrap to zero when a full command no longer fits. For 32 KiB this repeats the first aligned extent. Scattered reads vary the start across verified ranges and overlap.

| Burst | Completed bytes | Note p95 µs | Worst note µs | Peak frame µs |
|---|---:|---:|---:|---:|
| 512 B | 376,320 / 376,320 | 1,373 / 1,846 | 1,382 / 1,865 | 795 / 796 |
| 2 KiB | 753,664 / 753,664 | 1,418 / 1,358 | 2,012 / 1,365 | 873 / 874 |
| 4 KiB | 905,216 / 905,216 | 1,440 / 1,432 | 1,467 / 1,986 | 873 / 873 |
| 16 KiB | 1,064,960 / 1,064,960 | 1,580 / 1,610 | 1,602 / 1,620 | 871 / 874 |
| 32 KiB | 1,081,344 / 1,081,344 | 1,752 / 1,374 | 1,769 / 1,382 | 871 / 871 |

With 32 KiB scattered reads, 16× and 32× tempo each returned all 384 events. At 32× we requested repaints every 8, 7 and 6 ms. The R96 sender allows eight lamp packets per tick. The last achievable request is seven ticks for 55 lamps. Repeating 7 and 6 ms twice gave 163 and 173 completed panels respectively in each 1.2 s window, including drain. A 6 ms budget would require about 200. Timer quantization also reduces delivered rate at 7 ms. The worst matching reply reached 4,036 µs. This is a repaint limit. We did not find a repeatable endpoint exhaustion or USB transfer failure up to 32 KiB.

## Panic, fallback and release

- A full 32 KiB scattered performance delivered 7,929,856 bytes and 120,065 lamp messages. In a second run we stopped submissions after five seconds, drained and checked 2,457,600 bytes and finished all eight bars. No replug.
- [Panic](results/panic.txt) during Delta's first note froze the music counter at 4,219 and cleared the gate and voice. The next 1,070 observed packets were zero. Reads stopped after the outstanding command, all 192 MIDI replies arrived and fresh Play restored the complete score. The CDC command and status round trip took 3,972 µs. This includes serial transfer and is distinct from the SOF mute guard.
- A masked card exercised the absent-profile branch without disturbing the hub. Losing renewals closed both directions after 401 frames. Reopening succeeded. Physical removal and DAC reception remain unverified. R105 native fallback was verified idle separately. No automatic native audio failover was exercised in the SRAM probe.
- [Silent handback](results/release.txt) at **2026-12-22 01:22:11 UTC**. Verified R105 flash before directed SRAM boots on 5-1. Reboot returned to R105 in Panic with the host, SD, USB reader, speaker, gates and voices off. GP18–21 and GP10–13 stayed released. Bravo R102B stopped and cleared, Charlie R95net unchanged. Both passed 20/20. Delta Halo104 app status passed via P3. Probe 7-1 unchanged, slot 0, bridges disabled, SWD deselected, OE and pulls zero. Recovery remains Alpha native serial BOOTSEL/watchdog, Bravo and Charlie by assigned probe or existing recovery, Delta resident P3 updater only. No access to 3-3.

## Check the evidence offline

From `labs/usb-descriptors`, run `python3 r112/measure.py` to validate the [saved counters and relative MIDI times](results/counters.json.gz) against [runs.csv](results/runs.csv). Units are microseconds except percentages, packet counts, byte counts and `rd_p95lt_ms` (exclusive millisecond histogram bound). `usb_frames` includes the silent lead and tail. The core 0 steady window starts after open and ends before close. Times in Alpha rows are receipt, dispatch delay and prior HCD delay. Bravo rows carry submission, schedule lateness, return delay and IN completion delay. Each board has its own zero.

Build with `bash r112/build.sh base120`, `base` (144 MHz), `off` or `on`. The four rebuilt SRAM images matched [the logged SHA-256 values](results/discovery.txt). The [player guide](PLAYER.md) covers dependencies. Use `python3 r112/codec.py`, `bash r112/reference.sh` and `python3 r112/preview.py` for the encoder and browser preview. With the lab server running, `PLAYWRIGHT_BROWSERS_PATH=/opt/playwright /opt/browser-venv/bin/python -B r112/page.py http://127.0.0.1:8111` runs the muted null-sink test. These offline checks do not open hardware. The separate operator harness requires the R102 build cache and was specific to this allocation.
