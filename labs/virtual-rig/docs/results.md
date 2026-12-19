# R10 · Three tabs in Chromium

[Hear the replay](replay.wav) · [Inspect the chord](held.png) · [Read the deliveries](browser.json) · [Reproduce the checks](../R10.md#reproduce)

On 19 December 2026 the browser rig delivered **972 of 972 expected messages** in the timing trials. The 48 kHz trial measured **1.5 ms p95 interval error at the synth** and **1.7 ms at the returning lights**. A hidden tab's ordinary 50 ms interval ran roughly once a second. The SharedWorker scheduled the MIDI batch, so note timing did not depend on that page timer.

## What played

[The fixture](../web/three/phrase.js) plays C4–E4–G4 together, short C5 and A4 notes, F4, then E4–G4–C5. Controller sent 18 triplets. Sequencer recorded the same bytes and offsets, then replayed them to Synth. Synth returned 18 light changes to Controller. The JSON's `replay` array has the 36 receiver records for that second pass. Its first C4 is `90 3C 60`, and the first green reply is `96 00 15`.

The WAV is a mono copy of the synth's master bus during that replay, 90,927 frames at 48 kHz, 16-bit PCM, 1.894 s. [The test tap](../tests/replay.cjs) trimmed leading and trailing digital silence. The two gaps at 0.44 and 1.45 s contain zeros. The final analyser peak was zero. The test used Chromium's silent audio destination. No microphone, speaker, remote audio stream or hardware was used.

## Timing evidence

[No AudioContext](timing.json) and [local audio rendering](timing-render.json) each contain three foreground choices. Each choice ran the phrase three times with exactly two hidden documents. The worker scheduled each batch 50 ms ahead. Sequencer and Synth kept the initial target for their replies. Three phrases × 18 messages × 3 receiving ports × 3 foreground choices × 2 modes gives 972 receipts. The test checked bytes, target offsets, increasing sequence numbers, nondecreasing stamps and actual `document.hidden` at each receiver.

Each cell below gives **p95 lateness / p95 absolute interval error** in ms with 48 kHz rendering. Each row for one foreground tab uses 54 deliveries and 51 gaps per receiving port.

| Foreground | Capture in Sequencer | Voices in Synth | Pads in Controller |
| --- | ---: | ---: | ---: |
| Controller | 2.3 / 0.9 | 3.9 / 1.5 | 4.8 / 1.7 |
| Sequencer | 2.2 / 1.2 | 3.4 / 1.4 | 3.8 / 1.2 |
| Synth | 2.1 / 1.1 | 3.4 / 1.8 | 4.4 / 2.5 |
| All, rendering | 2.2 / 1.0 | 3.5 / 1.5 | 4.1 / 1.7 |
| All, no AudioContext | 2.2 / 0.9 | 3.6 / 1.7 | 4.1 / 1.7 |

For each receipt, lateness is callback entry minus the original scheduled time. Jitter is the absolute difference between consecutive latenesses within one phrase and destination. This includes simultaneous chord notes with zero intended gap. Pooled percentiles use nearest rank over 162 delays or 153 gaps per port. With rendering, the worst synth and pad latenesses were 4.1 and 5.6 ms. The worst interval errors were 2.0 and 3.2 ms. These are MIDI callback observations. Buffering and acoustic delay at a listening device were outside the measurement.

**Background behavior.** The 50 ms control timer's median stayed at 50 ms in front and 999.7–1000.1 ms while hidden with rendering. Each of the nine rendered phrases produced a nonzero opening chord and a silent release, including six with Synth hidden. Switching tabs released a held computer key. The deliberate chord latch survived focus changes. Trace drawing pauses when hidden. The worker queues notes and the pages process messages without relying on animation frames.

**Method and limits.** Chromium 134.0.6998.35 on Linux under Xvfb, normal tab throttling, disabled GPU, muted destination. [The timing test](../tests/timing.cjs) uses a local DevTools pipe because ordinary Playwright focus emulation reported every page visible. It programmatically starts the same phrase in each foreground arrangement. Browser timers and load vary. The trial lasted about 21 seconds per mode and kept one document visible. Fully backgrounded windows, mobile suspension and prolonged OS sleep remain unmeasured. These browser fixtures do not simulate RP2040 or RP2350 execution, SRAM, PSRAM, flash or SD.

## Disconnection and recovery

- Closing Sequencer during the three-note chord retired generation 2. The remaining pages kept their connections. The synth released three voices locally, the analyser fell to zero and three lights went dark. The transport sent no inferred releases. A duplicate tab had been refused. Its explicit retry acquired generation 4, with no replay until fresh input.
- With a direct parallel cable, the synth had six voices. Closing Sequencer left exactly the direct three ringing. Closing a source during a queued phrase discarded subsequent attacks. Reopening Synth required a new local sound gesture.
- Cutting a cable before release deliberately left a held chord. Panic cleared it, allowed editing and held until Resume. The 125 ms return doubled the held voices and stayed quiet after Panic, removal and Resume.
- A nonresponding Capture in [the worker test](../tests/router.cjs) reached 128 outstanding messages and expired. The healthy Voices port received all 145 messages. Invalid directions, bad MIDI, a stale edit and delivery of an old scheduled light to a replacement were rejected. A late submission kept its original time, 15 ms earlier than the ordered stamp.
- The [browser checks](../tests/browser.cjs) used a loopback proxy with the Labs prefix, direct page opens, touch, keyboard and pointer input, both home-link gestures and widths of 350–1280 px. The container's network address on port 8106 served all three documents and real assets. The lab brief was outside the served tree. The authenticated external proxy was not contacted.
