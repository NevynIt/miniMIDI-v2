# What fits on this Pico?

**One 4×4 device at 48 kHz, all four MIDI cables echoing, CDC polling once a second.** Without synthetic DSP, USB and diagnostics used **11.43% of core 0**. Moving the audio through 64-frame blocks used **0.92% of core 1**. The mass-storage driver probed the test image during enumeration.

[Raw results](../artifacts/results.json) · [One observation per second](../artifacts/endurance.jsonl.gz) · [Four-channel WAV](../artifacts/tones.wav) · [Replay](../README.md#replay-the-measurements)

## Thirty minutes with 900 µs added to every audio block

| Measured on 16 December 2026 | Result |
|---|---:|
| Compared 4-channel frames, including the 400 ms tail | 86,421,575 |
| Wrong frames / stale frames before alignment | 0 / 0 |
| MIDI messages returned in order | 1,424,936 of 1,424,936 |
| Per cable, including releases | 356,234 |
| Host MIDI pair round trip, average / worst | 606 / 2,267 µs |
| Digital audio alignment | 320 frames · 6.667 ms |
| Audio deadlines missed / in-stream queue faults | 0 / 0 |
| Longest block including synthetic work | 912 µs of 1,333–1,334 µs |
| Core 0 average / peak | 11.88% / 62.9% |
| Core 1 average / peak | 68.47% / 68.5% |

**Data passed. The stricter timing check flagged eight capture callback gaps** above 1.8 ms. The longest capture gap was 2,006 µs and the longest playback gap was 1,014 µs. The callback counts differ by eight at 1,800 s. The trace shows no corresponding discontinuity in the returned samples. The cause remains open. The host comparator exited 0 and the overall runner exited 1, preserving the warning. The post-stop snapshot also records one underrun after the last in-stream reading. The 400 ms tail still matched.

The run used ALSA hardware PCM, 48-frame periods × 32, a 3 ms priming threshold in each direction and 125 MHz cores. Sampled playback feedback spanned 47.9972–48.0038 frames/ms. At one-second intervals, the playback and capture queues held 120–168 and 118–194 frames respectively. An earlier session ended prematurely at about 757 s. The full run above restarted from zero.

## What the services cost

Five-second measurements. Each cell gives average / peak utilization. USB windows target 1 ms and audio windows one 64-frame period. Peak readings truncate to tenths of a percent. Averages round individual windows to microseconds, so values can differ slightly at the displayed precision.

| Workload | Core 0 · USB | Core 1 · audio |
|---|---:|---:|
| Idle | 0.30% / 8.0% | 0.22% / 0.2% |
| Playback only | 5.47% / 12.7% | 0.55% / 0.6% |
| Capture silence | 4.27% / 12.6% | 0.82% / 0.8% |
| Capture four tones | 4.28% / 11.3% | 2.89% / 2.9% |
| MIDI only | 2.49% / 26.0% | 0.23% / 0.2% |
| Duplex loopback | 9.41% / 44.0% | 0.92% / 1.0% |
| Duplex + MIDI | 11.42% / 46.0% | 0.92% / 0.9% |
| Duplex + MIDI + CDC | 11.43% / 47.9% | 0.92% / 0.9% |

- Four tones added about 2.07 percentage points to core 1 compared with silent capture. Duplex increased core 1 use by 0.70 points over idle, including queue transfers.
- Idle includes running the profiler, clock and interrupts, bounding the fixed measurement cost within that baseline. IRQ time and traffic-dependent instrumentation stay charged to each workload. The observed 0.01-point difference from CDC polling is too small to separate from run variation.
- The [meter](design.md#measurement-boundaries) measures occupied time. Synthetic work runs after the queue transfer, so a real DSP patch that has to finish before publishing samples can change latency.

## Where the extra work broke audio

Each step ran for five seconds of simultaneous duplex, MIDI and CDC with 3 ms queues. One core at a time. The table shows the last clean request and the **measured increase in busy time** from the unloaded 11.43% / 0.92% baseline. The increase includes overhead, interrupt overlap and short startup transients.

| Pattern | Last clean request | Extra busy µs/ms | First failure |
|---|---:|---:|---|
| Core 1, each 64 frames | 1,320 µs per block | 987 | 1,330 µs, missed deadlines |
| Core 0, one burst per ms | 800 µs per ms | 768 | 900 µs, audio mismatch |
| Core 0, ten slices per ms | 10 × 98 µs per ms | 883 | Reached test limit |

**For the first DSP prototype, aim for 900 µs per block** (675 µs/ms), the 30-minute test point. It left at least 421 µs between the worst measured block completion and its deadline. At 1,320 µs the worst block already took 1,332 µs. At 1,330 µs the schedule fell behind, with 3,722 misses and a worst completion 34,771 µs after its scheduled start. These are observations on this device. The two cores’ limits were tested separately and cannot be added.

**Keep USB-side work short.** At an equal request of 800 µs/ms, single bursts and ten slices both passed. Their longest callback gaps were 1,106 and 1,078 µs respectively. At 900 µs/ms the single burst caused 18 long gaps and two queue underruns. The sliced run preserved the data. Near saturation the scheduler can skip remaining slices. At a request of 980 µs/ms, core 0 was 99.69% busy in total. The 883 µs/ms increase is an estimate of extra occupied time. Completed useful instructions were not measured.

## Queue selection

| Queue per direction | ALSA period × count | Digital alignment with 900 µs per block |
|---|---|---:|
| 2 ms | 48 × 32, three starts | 4.333 ms |
| 3 ms | 48 × 32, three starts | 6.333 ms |
| 4 ms | 48 × 32 | 7.667 ms |
| 8 ms | 48 × 32 | 15.667 ms |
| 2 ms | 48 × 8 | 4.333 ms |
| 3 ms | 48 × 8 | 6.333 ms |
| 3 ms | 96 × 16 | 7.667 ms |

All eleven five-second trials passed. Playback is prefilled and the host starts capture first, so these offsets depend on trigger order and block phase. Reducing the ALSA buffer from 32 to eight periods gave no measured improvement. This is a digital test without ADC, DAC or DAW plug-ins.

**For low latency, select 2 ms and 48 × 32.** The two-minute follow-up aligned at 192 frames (4.000 ms). All 5,779,076 compared frames and 95,152 MIDI messages matched. The worst callback gap was 1,011 µs. The 3 ms setting stays the boot default because it has the longer endurance record. A 2 ms setting has less margin and has only been checked in shorter runs.

## What appeared on Linux

This test used Linux 7.0.0-48-generic, RP2040 B2 on port 3-1, full-speed USB, TinyUSB from Pico SDK 2.1.1 and the [retained UF2](../artifacts/miniMIDI-rp2040-4x4.uf2). SHA-256 `980d353eb9f46951388f88f158653afced63cb6c7182434349eedcec63b74c3c`. Both sides of the comparison had the same 18 device and 503 configuration bytes. Product and MIDI names were checked separately.

| Interface | Observed route | How to use it |
|---|---|---|
| PCM | `hw:2,0` in and out | Select miniMIDI USB Lab once. Route one stereo track to outputs 1–2 and another to 3–4. Arm two stereo returns on inputs 1–2 and 3–4. Disable input monitoring for loopback. |
| MIDI | `hw:2,0,0` to `hw:2,0,3` | mM_MIDI 1, mM_MIDI 2, mM_LEDS, mM_SYNTH. Each cable passed the same note and release tests. |
| CDC | `cdc_acm`, ttyACM1 or ttyACM2 | The host tools discover the current node. |
| MSC | `usb-storage` | 34 device read callbacks during probing. Linux block devices are unavailable in this bench. FAT12 contents and write rejection were checked in native tests. |

- Four-channel capture returned 96,000 frames at 220, 330, 440 and 550 Hz. Each channel peaked at 4,096 counts. The MIDI-only test exchanged 1,188 messages per cable.
- An early stream restart triggered a TinyUSB panic. The [endpoint close fix](design.md#timing) was present for all reported measurements. We also primed RawMIDI input before sending and disabled ALSA active sensing on close after an unexpected MIDI byte in an exploratory run.
- A plain OpenOCD `reset run` during capture left both cores waiting on SIO lock 24. The reset helper now uses SWD to trigger a full watchdog reset on the target. Three consecutive attempts interrupted recording, re-enumerated, verified silent startup and passed a fresh duplex and MIDI test. The retained trial shows the USB address changing from 29 to 30. With both streams stopped the audio clock still advanced 189 blocks in 251,444 µs. Physical cable removal was not tested.
- A separate [2×2 profile](../artifacts/duo.json) named its ports Keys, Lights, Synths and Pads. All four labels appeared on Linux. All 521 descriptor bytes matched, stereo tones measured 220 and 330 Hz, and a four-second duplex check returned 210,784 matching frames and 3,328 MIDI messages. The 4×4 image was restored afterward.
- The [6×6 model](design.md#full-speed-resource-model) exceeds full-speed periodic bus time. Its firmware export is disabled. Neither USB conformance nor compatibility with other hosts was tested.
