# R02 · Switchback on three boards

[Digital results](r02.json) · [Score](score.csv) · [Clean +2 trace](base2.csv.gz) · [Loaded +1 trace](load1.csv.gz) · [Acoustic measurements](acoustic.json) · [Verified handback](handback.log)

**Use +2 for this route.** All three leads passed at ordinary load. A deliberately long synth job caused gaps at +1. One extra slot per processor removed every gap in the tested workload. The cost over +1 was 64 frames, or 1⅓ ms, across B and C together.

## Physical digital reference

On 19 December 2026, 15:39–15:45 UTC, three YD-RP2040 boards at 120 MHz ran 21 separate five-second takes. Both speakers and both board microphones stayed off. A sent timestamped MIDI on D0. B rendered a six-voice triangle synth with a decaying third partial from those messages on D1. C used its local dry history to add one 9/16-strength repeat 12,000 samples later. D2 carried the mix and a separate bypass copy. A sent four simultaneous channels to the computer. Every row below used the same 24 attacks and releases, including chords and a release before a retrigger at slot 3,225.

| Lead during slot 100 | B dry from first note | C bypass and echo from note | Ordinary matches | Loaded matches | Missed B sends per loaded take |
|---|---:|---:|---:|---:|---:|
| +1 → 101 | 64 frames · 1⅓ ms | 128 · 2⅔ ms | 4/4 | 0/3 | 62 |
| **+2 → 102** | **96 · 2 ms** | **192 · 4 ms** | **4/4** | **3/3** | **0** |
| +3 → 103 | 128 · 2⅔ ms | 256 · 5⅓ ms | 4/4 | 3/3 | 0 |

The start is the first frame of the scheduled A wire slot. The endpoints are the first nonzero audio samples on the returned USB timeline. The test did not time a key switch, analog converter, USB host stack or DAW playback. A timestamp is the slot where the batch travels. It gives B no separate future note deadline.

A recorded ALSA hardware stream had two seconds of head and tail allowance around the five-second run. [The decoder](../../host/compare.py) found the first complete marker once. It then compared all 240,000 consecutive frames, including silence, with no time stretching, moving alignment or trimming around a fault. Its [contiguous reference](../../src/render.cpp) shares the score, instrument and marker format with the firmware. It computes the direct and delayed paths with array offsets, independently of the circular tracks, wire format, DMA and USB adapter. This tests transport and timing. It cannot catch a synth error shared by both renders.

## Misses and releases

In each loaded take B kept one job in 120 busy until at least 860 µs after entry, starting at completed input 60. There were 62 such jobs. The 860 µs includes the render. +1 leaves at most 667 µs after input completion, +2 at most 1,333 µs. TX prefetch and the DMA copy guard reduce those budgets.

At +1 all 62 jobs missed their assigned send in **each** loaded take. B kept playing. It applied all 24 Note Ons and all 24 Note Offs, with no keys held at the end. A and C rejected 62 old B slots each. Seven event receipts went missing, three attacks and four releases. The recordings therefore show four missing release reports at each tap of the same chain. B’s counters distinguish that from an unplayed release. No late release tags were observed in any take. The [injected loss test](../../tests/core.cpp) separately drops a release before B and detects a held key.

Against the clean +1 render, the three failures had identical differences per take. Dry and bypass each differed at 731 frames, the echo at 1,457, the marker at 70. Some missed blocks contained only silence. C also repeated the gaps in its history. The first changed dry sample is frame 21,184 in slot 662. C’s return changes at 21,248 in slot 664. Across all four channels, 2,204 distinct frames differ. The +2 and +3 stress runs matched every channel exactly. This is a bounded test of isolated long jobs. Sustained overload can exhaust any fixed lead.

| Maximum in µs | A ordinary / loaded | B ordinary / loaded | C ordinary / loaded |
|---|---:|---:|---:|
| Job including packing and guarded publication | 132 / 132 | 214 / 867 | 111 / 111 |
| Job plus estimated receive backlog | 161 / 149 | 214 / 867 | 111 / 111 |
| Interval between service polls | 165 / 164 | 215 / 869 | 112 / 112 |

These are integer microsecond readings from [the board service loop](../../firmware/bus.cpp). Backlog uses the larger receive DMA count above one full slot, converted at 384,000 words/s. The highest queue reading was 334 words including the 256-word slot being consumed. A’s longest USB callback gap was 1,139 µs. All 21 takes completed 7,500 slots on each board. No RX ring overruns, PIO debug flags, USB underruns, USB overwrites, short TinyUSB writes or ALSA overruns were seen. Missed B publications are a separate counter.

## Replay a take

Run [the offline checks](../../README.md#reproduce-offline) from the Audio Buffers lab. The measurements in [r02.json](r02.json) contain the initial and stress-capable UF2 digests, the per-take counters and a SHA-256 digest of exactly 1,920,000 bytes starting at the first wire slot. The first nine takes used `bbdbfc3`. The remaining 12 used the stress-capable image at `c06a6c7`, including three ordinary controls. Both versions gave the same ordinary PCM at each lead. Raw room recordings never enter these files.

```sh
build/render 2 > build/clean.s16le
build/render 1 --stress > build/missed.s16le
sha256sum build/clean.s16le build/missed.s16le
gzip -dc docs/results/base2.csv.gz | sed -n '602,608p'
```

The digests start with `8cac9db0d1` and `a629516a85` respectively. The simulated miss leaves B’s previous DMA image in place every 120 jobs at +1. The receivers execute their usual validation. The damage arises from that decision, without patching zeros into a rendered WAV. The simulated schedule replays observed decisions. Only the bench provides CPU timings.

* [score.csv](score.csv) gives A’s ordered events. All frame and slot numbers start at zero. MIDI status and key are decimal. Order resets per slot. The score is the event source. Returned tags identify the source slot and counts of events applied as a batch.
* [base2.csv.gz](base2.csv.gz) and [load1.csv.gz](load1.csv.gz) each contain 7,500 rows derived from physical USB. `frame = wire_slot × 32`. The B and C source columns report the originating A event slot, or −1 without a receipt. On/off are counts within the batch. Held is the transmitted key count, zero when a missing block was substituted. Peaks are absolute signed PCM16 magnitudes per block. `marker_ok` compares the tag with the clean reference. Missing silent data may leave the tag unchanged. Use the board counters when counting misses.
* For +2 the first event is `600,19200,0,144,62,107`. B’s first dry block is 603, frame 19,296, peak 2,305. C’s first bypass and mix block is 606, frame 19,392, peak 2,305. The repeat first differs from bypass at 981, frame 31,392, peak 1,296. The two events in 3,225 are visible as one on and one off at 3,228 and 3,231.
* Raw diagnostic frames contain four interleaved little-endian 16-bit integers. Channels 1–3 are dry, bypass, echo. **Keep channel 4 out of the monitor mix.** Its first eight samples per time slot are −2,048, wire slot plus one, B and C event source slots plus one (zero if absent), B and C counts packed as 16 × on + off, then B and C held counts. The remaining 24 values are the negated offsets 8–31. These compact tags cover this five-second fixture only.

## Wire and memory

A owns GP8 BCLK and GP9 frame sync. GP4, GP5 and GP6 carry the A, B and C lanes respectively. Each lane sends 16 × 16-bit channels per frame, eight 32-bit words MSB first. That is 12.288 Mbit/s per lane at 48 kHz. A time slot is 32 frames, 1,024 bytes per lane or 64 bytes per channel. PIO1 runs one transmitter and two listeners per board, with three DMA channels. The two followers wait for sync before driving their assigned data pins. See [the original transport](../../../probe-hub/experiments/transport.pio) and [the driver](../../firmware/bus.cpp).

| Lane | Channel 0 | Channel 1 | Channel 2 |
|---|---|---|---|
| A, D0 | System | Up to eight short MIDI events | Idle |
| B, D1 | System with applied-event receipt | Dry | Idle |
| C, D2 | System with forwarded receipt | Echo mix | Bypass |

Channels 3–15 stay idle. [Wire](../../src/wire.hpp) packs the sender, type, length, slot, fixture lead, receipt and a two-sum check. The map appears at slot zero and every 150 slots. MIDI carries its own slot and check. Only note messages are needed here. Flags are reserved at zero. The fixed route validates the assigned map. This test assumes one lead across the fixture. The broader [system channel design](../adr/0009-advertise-lane-maps.md) remains open for later work.

The separate hardware rings occupy 3 × 8 × 1,024 bytes. One 1,024-byte staging block lets the driver skip a send if DMA is already within three frame times. Local musical tracks remain continuous writable PCM. The four sizes are 256, 1,024, 4,096 and 16,384 samples. Each keeps three future slots and a slot in flight. They leave 4, 28, 124 and 508 complete past slots. C uses the largest for its 375-slot tap. The uniform node includes that storage on all three boards for this test.

A’s diagnostic ring holds 1,024 four-channel frames, primed at 160. USB takes 47, 48 or 49 completed frames in order per packet, crossing slot boundaries as needed. The stock stereo demo is paced instead by a fixed 48-frame USB consumer. The callback copies a packet into TinyUSB. Later edits to the track cannot alter that packet. The bench test provides no long-duration drift limit.

An [offline check](../../tests/core.cpp) ran two simulated minutes each at −1,000 and +1,000 ppm producer drift against regular USB pulls. Samples stayed in order with fewer than 256 frames queued, zero underruns and zero overwrites. This isolates the read cursor from host jitter.

| Image | Target | Flash image bytes | SRAM span to BSS end | Main stack reserved |
|---|---|---:|---:|---:|
| Digital bench | RP2040 Cortex-M0+, measured 120 MHz configuration | 44,596 | 121,756 | 8,192 |
| Stock Pico | RP2040 Cortex-M0+, SDK default clock, build only | 30,380 | 168,632 | 8,192 |
| Stock Pico 2 | RP2350 Cortex-M33 softfp, SDK default clock, build only | 29,216 | 166,948 | 8,192 |

These are linker spans from flash base to `__flash_binary_end` and SRAM base to `__bss_end__`, including alignment. The stack is separate. All three are single-core, copy-to-RAM builds. No peak heap, live stack or physical RP2350 figures are implied. Native sizes are 33,948 bytes per node, 126,428 for three simulated peers with wire buffers, and 8,212 for the USB track. Both 264 KiB and 520 KiB profiles fit this internal-memory workload. External RAM and SD use are zero. An optional 8 MiB bank would hold 256 full 32 KiB histories by capacity alone, before reservations or contention. No external-memory timing or SD performance was tested.

## Acoustic return

In a **separate** local fixture after the digital run, A sent a 160 ms chirp through its speaker. Its microphone used the same I²S clock. B’s microphone used a separately started clock with a GPIO cue. C sent only zeros. There was no USB audio, TDM audio or live monitor in this fixture.

The [fixture builder](../../host/build_lag.py) takes the paired PIO, fail-silent control loop and CRC transfer from Probe Hub commit `944f99fd6199415ec589120b974a3ad0fdb3f7d7`. It substitutes a 750–3,150 Hz linear chirp with 20 ms smooth fades and restricts output to A at −72 to −60 dBFS peak. The signal begins at local frame 8,640. Only the two 7,680-frame response windows were transferred, after the clocks stopped. They stay private outside Git. [Numerical summaries](acoustic.json) include levels, peaks, matched harmonics, lost samples and timing.

Solo meters on B and A and simultaneous zeros came first. With zero input to the amps, explicit mute stopped at 9,626 frames. Withheld heartbeats stopped at 9,376. Both checks stopped all three boards. Attended pulses at −72 and −68 dBFS gave weak but similar delays. We stopped increasing at −64 dBFS and repeated twice at that level. No clipped samples, input losses or new UART errors were recorded. The final zero run returned steady AC RMS of −84.50 and −76.88 dBFS. The room level varied. Harmonic correlations include background and give no distortion or speaker power rating.

| A output at −64 dBFS | Matched peak frames, three trials | Peak delay | Peak above median at 30–70 ms |
|---|---|---|---|
| A microphone | 75, 75, 75 | 1.56 ms | 28.1–29.0 dB |
| B microphone | 82, 83, 83 | 1.71–1.73 ms | 37.0–38.8 dB |

[The estimator](../../host/latency.py) finds the maximum magnitude of the complex chirp correlation over 0–10 ms. Its synthetic check recovers known delays and an inverted signal. The −3 dB region on A spans roughly 33–41 frames. A consistent peak is not a sample-accurate first arrival. Filters, the speaker, air path, reflections and microphone all contribute. B also includes cue and clock uncertainty. Do not add these values to the digital results to estimate a key-to-ear or PC round trip.

## Operator record

The [bench wiring and handback](../../../environment/BENCH.md) and [assignment rules](../../../orchestration/rounds/README.md) apply. The session used a separate bench assignment and the dated acoustic window. Only A, B and C received temporary images. The probe at USB path `3-1` stayed on the bench profile. A’s USB capture device at `5-1` was matched by serial and device ID before selecting its ALSA hardware stream. The powered hubs and isolated speaker wiring stayed as fitted.

The operator built `./build-pico.sh bench`, verified the baseline with [rig.py](../../host/rig.py), installed the digital fixture, ran [take.py](../../host/take.py) with each lead, then verified and replaced it with the stress-capable version. B and C arm before A starts the clock. Each take stops automatically. OpenOCD 0.12 crashed on exit during broad USB enumeration with the audio device connected. We stopped, checked the running images and constrained CMSIS-DAP to the bench VID, PID, serial, bulk interface and USB location before continuing. The acoustic sequence used a separate image, build ID `8dcad01a8476`, and the local stop latches. The dated permission has no standing effect.

At 15:50:26 UTC all three boards were back on **01604f693d9d**. The [log](handback.log) records all three verified writes and flash comparisons, UIDs, advancing heartbeats, GP18–20 and PIO idle. C reported two hubs, one audio interface, one Studio and one APC. Cumulative UART errors stayed at 0/7/2 and overflows at 1/0/0. SWD was deselected, bridges disabled and no operations pending. The probe, slot registry and SD card were unchanged.
