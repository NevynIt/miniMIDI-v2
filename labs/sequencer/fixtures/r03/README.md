# R03 · Jump to nine

[**Hear the two landings**](two-landings.mp3) · [Event trace](trace.csv) · [Score](../../examples/jump.js) · [Transport contract](../../docs/interface.md#timing-choices)

Both takes play the same A4 at bar 9. Listen for the D underneath it.

| In the 13 s clip | Bar 9 arrives | Program | Expression | Cable | D3 |
|---|---|---|---|---|---|
| Straight, starting at bar 8 | 2.0 s | Pluck | 40 | B, right | Released |
| Jump, starting at bar 1 | 8.5 s | Pad | 112 | A, left | Still ringing until Panic at 12.5 s |

The player skips the D3 release at bar 3, Program Change at 4, eight CC11 steps at 5–6 and the cable change at 7. A high E played just before the jump still echoes. The second landing sounds fuller and louder. There is no state reconstruction.

## Play it offline

From `labs/sequencer` run `make jump` and open `build/r03/jump.html`. Everything is embedded. The test uses the real C++ sequencer in WebAssembly and two simulated stereo destinations through the existing Web Audio monitor. No MIDI device, board or server is needed.

1. Choose **2 → 9**. The D keeps ringing even when playback pauses after bar 10.
2. Tap **3** to play its recorded release. Tap **4**, **7**, then **9** to change the instrument and wiring before the next landing. Try **9** several times like a pad.
3. Choose **2 → 9 + ¹⁄₁₆**. The A is gone. **Panic** silences the monitor and clears the held note. **Resume** permits new input without replay. A ▶ button starts a fresh comparison.

## Read the trace

At 120 BPM the clock runs at 48,000 frames/s, 24,000 frames per beat, 96,000 frames per bar. `frame` counts elapsed frames from zero. `tick` is the musical position, 2,880,000 ticks per beat. Both start at bar 1. Rows are in delivery order. `jump` and `panic` are caller actions, with no MIDI payload. Panic records the location before rewind. Its outgoing releases and pedal/all-notes-off messages follow at the same frame.

| Run | What to check in [trace.csv](trace.csv) |
|---|---|
| `straight` | At frame 768,000 the landing cue and A4 arrive at tick 92,160,000. |
| `exact` | At frame 96,000 jump to the same tick. The same cue and A4 arrive once. Only 32 musical messages through bar 10, versus 113 straight. |
| `between` | Land one sixteenth late. Neither the marker nor A4 plays. F4 starts at 108,000. The missed attack never reserved a gate-off. |
| `backward` | At 792,000 return to bar 2 with the pluck, 40 and B intact. At 804,000 the owed E4 release precedes the second A4. |
| `repeated` | Land at 96,000, 114,000 and 132,000. Three A4 attacks. The one-shot marker fires once. |

`track`, `port`, MIDI `status`, `a`, `b`, `source` and `id` are the sequencer output. Port 0 is playback, 2 echo, 4 direct and 5 cue. The final four columns are receiver state after each message. Only this fixture maps CC20 to a cable and Program Change 0/1 to pad/pluck. The sequencer has no knowledge of those choices.

**Handoff matters.** The E5 hit at 84,000 commits a gate release and an echo. In both paths the release and echo attack reach the sink at 102,000 and the echo ends at 120,000. The literal D3 key-up is an independent score row. Crossing it by a jump creates no obligation. The [native check](../../tests/check.cpp) also models an attack accepted at 95,999 with 48 frames of downstream latency. See the [Stop agreement](../../../orchestration/docs/adr/0002-stop-at-handoff.md). The page latches Panic at the test destination. External responses and physical Patchbay behavior are outside this run.

## Reproduce

```sh
# In labs/sequencer, using the local Emscripten, Node, Chromium and Python Playwright installations
make jump-listen parity sanitize score-test
bash tests/jump-arm.sh
```

`make jump-trace` checks native and WASM output against one another and the 504-row fixture. `make jump` also runs the native checks, builds the offline page and renders both WAVs in muted Chromium. `jump-listen` uses FFmpeg to put the last 6.5 s of the straight render and the 6.5 s jump render side by side with the same gain. Outputs stay under `build/r03/`.

**19 December 2026 · offline evidence.** 8,729 native checks passed, also under ASan and UBSan. The existing 564-snapshot parity suite matched 2,735 events. Chromium at 1140 and 350 pixels exercised the controls, including a live CC11 edit to 73 before jumping. For 0.65–2.70 s after landing, stereo PCM16 RMS was 96/568 straight and 1,768/297 jumped. Between 350 ms and 50 ms before Panic the louder channel measured 0 straight and 1,061 jumped. Both were zero 100–450 ms after Panic.

| Compile only · Arm GCC 12.2.1, Thumb, `-Os` | Player SRAM | `seek` symbol | Own stack frame |
|---|---:|---:|---:|
| RP2350 / Cortex-M33, softfp, FP + DSP | 77,576 B | 804 B | 56 B |
| RP2040 / Cortex-M0+, soft float | 77,576 B | 928 B | 72 B |

The bounded player adds one 64-bit offset to keep Capture on elapsed musical time. No PSRAM or SD is used. Symbol sizes exclude callees and final link overhead. No clock rate, device latency or hardware deadline was measured.

**For R04.** Use the exact and between traces as the timing baseline. Keep the distinction between a stored row and an already consumed one-shot request. The CC20 test adapter is disposable. Production route edits and direct slot selections remain open.
