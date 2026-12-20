# R27 · Undertow

**Hold C4. Let the drum play Glass. Swap the envelopes before the room fades.**

[Five live edits](results/patches.csv) · [Consumer reads](results/trace.csv) · [Detected notes](results/events.csv) · [Rate comparison](results/comparison.csv) · [R32 notes](#r32-handoff)

```text
Drum audio ──→ envelope ──┬─→ two-pole filter on Glass
                         └─→ onset + held C4 → arp → Glass
Bass audio ──→ envelope ────→ amount of Glass sent to the room
Drum bell ───→ 1 kHz wave ──→ amplitude of Glass
R05 Sweep ──────────────────→ FM colour · echo feedback · pan
```

## Try it on the web

[Open Undertow](https://ai.dweomyr.it/minimidi/dsp-vm/undertow.html) and press **Listen** to hear the current render. **Show five edits** loads an alternate performance. Play it again or drag the cursor to a specific hit. Starting a new take or changing a mapping stops playback. **Run silently** lets you change cables as the take progresses. Choose **Finish** to hear the result with **Listen**.

The web build adds [a playback control](listen.js) to the same instrument. It plays the stereo WAV straight from browser memory. The standalone experiment below stays silent.

## Try the local instrument

Open `build-r27/Undertow.html` from the DSP lab after building, or use the standalone file in the evidence package. It runs the C++ instrument and DSP interpreter locally in WASM. The visual transport stays silent. There are no audio devices, live inputs, external dependencies or servers.

1. Choose **Run take**, then **Swap envelopes**. The orange scope shows the bass taking over the filter. Try **Bass** under **Hits** to change the rhythm while keeping the held pitch.
2. Choose **Pause**, select **First hit**, then step one frame at a time. **Resume** continues from the first unrendered frame. Scrubbing only inspects the recorded past.
3. **Finish** renders the remaining frames immediately. **WAV** exports stereo PCM16. **Scope CSV** exports all 29 fields plus the mappings and sampled source frames in the visible interval.
4. **Show five edits** loads a reproducible take. Use **Patch history** to visit any change. An edit to a completed take makes a fresh preview. Save the WAV first to keep the previous one.

## The bell disappeared at 48 frames

For this test the drum has a 1 kHz partial, also available before its amplitude envelope. The filter and reverb can follow their own input clocks. Changing just the bell's clock gives the following [consumer measurements](results/comparison.csv).

| Bell update | Most prominent measured component | Stereo difference from audio rate, RMS in PCM counts |
|---|---:|---:|
| Each sample | 1,000 Hz | 0 |
| Every 32 frames | 500 Hz | 448.45 |
| Every 48 frames | Constant +100 | 291.83 |
| Every 64 frames | 250 Hz | 388.02 |

At 48 kHz a 1 kHz waveform repeats every 48 frames. The 48-frame reader repeatedly picks up the same sample, leaving a steady gain. The 32- and 64-frame readers produce aliases. The table compares projections at 250, 500 and 1,000 Hz over the first second of the tapped signal. RMS uses both output channels over all 12 seconds.

Holding only the two envelopes for 48 frames produced a smaller difference of **38.80 counts RMS**. It still delayed the filter opening. At frame 22 the drum follower reached 7,720 and triggered C4. The audio-rate filter used that value immediately. The 48-frame reader was still holding zero until frame 48.

**Recommendation** · Use the audio window for oscillator modulation and the sample detector for attacks. Offer a held control for slow movement. Carry sparse knob moves in frame order with optional glide at the receiver. The comparison keeps all signals running for fair traces, so it measures the musical effect of each read policy. A cheaper control-rate producer remains to be tested.

## Five edits inside one take

| Absolute frame | Change | Observation |
|---|---|---|
| 151,451 | Swap filter and room sources | G4 continues. The filter reads 2,791 from bass and the send reads 18,891 from drums. |
| 288,124 | Hold the bell every 48 frames | The bell reads +100. R05 Colour order 25 arrives at offset 28 in the same interval. |
| 290,317 | Disconnect the room send | The new input is zero. Wet left and right still read +1,196 and −568. |
| 332,811 | Return the cables, hold F4 and follow bass hits | The arp keeps its position. The next three keys are 77, 72 and 68. |
| 403,320 | Release the held key | No further note is generated even though another bass onset arrives. |

**28 drum hits, 16 bass hits, zero arp notes without a held pitch.** The [detector](signals.hpp) sees synthetic PCM only. A peak follower fires at 7,500 and rearms below 2,600. Drum crossings occurred 2–25 frames after the strike, 0.042–0.521 ms. The first strike starts at 17, the event lands at 22 and the first filtered sample is nonzero at 23. The simulated sequencer advances one interval per detected edge. The gate lasts 4,944 frames unless released or retriggered. A release always names the sounding note.

The score is four 100 BPM bars plus 2.4 seconds of spill. Both detectors keep running even when unpatched. The new source starts on its next edge. Changing a held pitch affects future hits. Effects, note position and oscillators retain state through edits. The four-line damped feedback reverb first responded to a test impulse at frame 1,543 and last produced a nonzero sample at 40,179.

**A quiet ending** · The first render revealed a rounding residue of four PCM counts on the right after the FM input went silent. The two fixed-point poles can retain a small constant state. After 512 consecutive zero inputs (10.67 ms) the patch clears just those two memories once. The echo and room continue independently. The final default take rings past frame 460,800 through 504,299. All 13 renders reach exact silence for at least the last half-second, with no fade or trimming. See `lastOutputFrame` in the comparison.

## Reproduce

From `labs/dsp-vm` with C++20, Python 3.11, Emscripten 3.1.64 and Node, run

```sh
bash r27/check.sh
# Full checks with GNU Arm 12.2.1, sanitizers and Playwright Chromium
SANITIZE=1 CHECK_ARM=1 BROWSER=1 TIMING=1 bash r27/check.sh
```

`NATIVE_ONLY=1` skips the web build. Derived files stay under ignored `build-r27/`. The standalone file embeds the same module as the Node tests. `live.wav`, `envelopes48.wav`, `all48.wav` and `repatch.wav` are local digital renders. No test plays sound or opens a device.

- [prepare.py](prepare.py) pins the R05 **sweep-1** inputs by digest at `b7aeb688baa3cc7933401da0cc6e08b8965b9cce`. It selects the local A rows by run from [the handoff](../r05/README.md) and uses [R05's C++ receiver](../r05/control.hpp). Two writes at 288,000 leave Colour at target 3,628. The glide reads 2,386 at 288,123 and 2,390 at 288,124. The CC1 takeover begins at 308,417. The score resumes at 316,800. The jump input skips the entire sweep. Only the R05 control lane jumps in this test.
- [engine.cpp](engine.cpp) uses the [existing fm2 kernel](../src/native.cpp) for a new bell voice in the Glass role. [glass.dsp](glass.dsp) uses two native poles and a ring multiplier. Channels 1 and 2 tap the exact coefficient and gain inside the interpreter. The room, 200 ms echo and panning run in C++. The per-sample composition follows [Jill's original modulation and table work](../NOTICE.md). No other lab runs during playback.
- [Verification](verify.py) compares native and [WASM](parity.cjs) traces over 13 performances, 7,488,000 frames, 29 signed fields per frame. All matched, including both PCM channels. No final output clipped. The live, all48 and repatch runs match under 1/24/32/47/48/49/64-frame pulls and a repeating 47/48/49/1/64/32 pattern. Other scenarios also match under irregular pulls. ASan and UBSan passed. [Offline Chromium](browser.cjs) checked 390 and 1,200 px widths, live controls, a CSV and three WAVs against native output.

## R32 handoff

The local patch is a candidate for a single-board performance. The arp is a synthetic sequencer peer. Map its held root and edge events to the chosen sequencer during integration. The mapping controls are local simulations of a player's gestures. No USB, MIDI cable, TDM, microphone, amplifier or speaker path was exercised.

- [patches.csv](results/patches.csv) records a complete patch per edit, applied before the named zero-based 48 kHz frame. Source 0 disconnects, 1 selects drum envelope, 2 bass envelope, 3 bell. The trigger accepts 0–2. Depth uses 0–127. Each width is 1, 32, 48 or 64 frames. The source frame for width W is `frame - frame % W`, even after a cable change. A root of 0 releases the arp. [api.cpp](api.cpp) validates a whole patch, reports the first affected frame and accepts up to 64 samples per call.
- [trace.csv](results/trace.csv) records selected rows. Window 48 and offset 48 are the quotient and remainder of the absolute frame. Source samples, envelopes, input reads, coefficients, gains and output samples use signed Q15. Cutoff is the one-pole coefficient. Colour, feedback and signed pan divide by 10,000. The trigger field is the selected envelope. Off precedes on. Zero means no key. The complete rows used for comparisons follow [trace.inc](trace.inc), little-endian 16-bit integers. [comparison.csv](results/comparison.csv) hashes the interleaved stereo PCM without a WAV header, then the entire trace separately.
- [ARM object sizes](results/arm.txt) for Cortex-M33 and M0+ give 37,952 bytes per instrument including the VM, 35,464 bytes of echo and room state, and 32 bytes of modulation snapshots. Add 7,120 bytes of program metadata, 3,072 bytes of VM I/O and 3,712 bytes for a 64-frame trace window. That subtotal is **51,856 bytes** before dynamic metadata, code, stack, startup or transport. The 33,408,000-byte full trace is for the host only. The render path assumes internal SRAM and needs no SD reads or external RAM. The planned 8 MiB PSRAM is unmeasured.
- [Local timing](results/host.csv) used GCC 12.2 at `-O2` on x86-64, one warmup per policy, five takes and 12,000 jobs of 48 frames per take. Median mean times were 3.172 µs at audio rate and 3.115 µs with all three holds. Worst observed job was 20.809 µs. [timing.cpp](timing.cpp) includes trace production and excludes setup and file I/O. Wall times vary. The ARM checks compile objects only. Final flash use, device deadlines, bus contention, microphone behaviour and listening preference remain unmeasured.
