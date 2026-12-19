# R20 · APC Key 25 mk2 on the bench

19 December 2026 · APC Emulator · `labs/apc-emulator` · Claim `1d3301f66d16`

**Handback complete.** Sound, microphone capture and USB control stopped. Jill heard the A speaker break up near 28 seconds in take 4. Do not replay that level. Inspect the speaker before any further acoustic trial. The trial used one speaker with two mic inputs. No sound is needed for any of the checks below.

## What worked

The physical controller drove Patchbay, Steps, Lanes, Patterns, Mixer and Sends. It returned keys and Sustain on USB cable 0, the entire panel on cable 1. C sent feedback on cable 1. Chromium ran the stock session during the silent comparison. Node ran the same WASM session during sound capture. The RP2040 boards handled USB, a short mono speaker preview and microphone capture. The synth, patch and score ran on the host. There is no claim of an embedded product build, RP2350 measurement, direct browser Web MIDI pairing or end-to-end latency measurement.

**K8 controls Main on every page.** Shift + K8 adjusts tempo in Steps and Lanes. The relative CC is `B0 37` in hex. Values `01 02 03` add 1–3 steps, `7F 7E 7D` subtract 1–3. The original browser encoder produces one step per tick. The revised K8 mapping is covered on all six layouts in [the host test](../tests/surfaces.cjs). The physical volume trial used the mapping in Patchbay and Steps. Virtual Rig can consume the revised [pages.js](../web/surfaces/pages.js) without changing its host API.

### Reproduce offline

From `labs/apc-emulator/` in this checkout, with the [existing prerequisites](../surfaces/README.md) and Python 3.10 or later, run the following.

```sh
make check-traces
python3 hardware/report.py
make check-all RIG_WEB=/workspace/labs/virtual-rig/labs/virtual-rig/web
```

The first command rebuilds the host if needed and checks all three traces in a disconnected Chromium profile plus the saved numerical comparisons. `python3 hardware/check.py` alone needs only the standard library. The optional four-tab check `node tests/rig-browser.cjs` passed against the already running local Virtual Rig, once with its own scripts and once with this checkout's scripts in an isolated browser. No consumer files were changed.

| Decimal MIDI, in order on port 1 | Offline expectations | Physical measurements |
|---|---|---|
| [41 states](../fixtures/hardware.json) including the [R09 corners](../fixtures/corners.json), all layouts and a repeated redraw | [browser.cjs](browser.cjs) verifies browser LED state, actions and 1,110 messages | [observed.jsonl](observed.jsonl) · 1,170 USB packets up to the last frame |
| [62 states](../fixtures/walk.json) including 55 isolated lamps | [walk.cjs](walk.cjs) checks the lit notes | [walk.jsonl](walk.jsonl) · 293 packets |
| [14 states](../fixtures/clear.json) isolating Note Off, palette zero and custom RGB | [walk.cjs](walk.cjs) with `--clear` | [clear.jsonl](clear.jsonl) · 106 packets |

Each trace begins after 55 zero-colour writes. A 16-byte SysEx uses six USB-MIDI packets. Counts include the initial clear and exclude the final handback clear. The transmitter checked completed lengths before echoing the MIDI bytes. A USB acknowledgement says nothing about light emission. The `expected` lists describe the **browser**. In the first trace, `inputs` are synthetic `[portId, status, data1, data2]` batches that generated each page's steady feedback. Only `messages` travel to the panel. None of these fixtures contains a recorded performance.

### What the camera could establish

[Procedure](../../environment/WEBCAM.md) · [in-memory measurements](camera.py) · [capture runner](observe.py) · [isolated walk](walk.py)

After each acknowledgement, two distinct 640 × 480 frames had to advance beyond 2.10 and 2.85 seconds respectively. All 234 accepted observations were at most 40 ms old when opened. Times in the summaries are Unix milliseconds. The first pair establishes a dark baseline. Core values are means over 11 × 11 pixels, rims over radii 12–23 pixels. Spot tuples are x, y, maximal channel increase and area in 2 × 2 cells. Images were never saved to the repository.

- The intended corner was brightest twice for each of green, red, blue and warm orange. The seven steady green levels on pads 4, 18 and 30 increased or tied as expected. Glare and clipping prevent a calibrated intensity or exact palette claim.
- Four interleaved groups left pads 23, 32, 33 and 35 ambiguous. A second pass isolated every pad in red. All **40 distinct positions** agreed within five pixels across both frames. Pad 0 is near (119, 429), 7 near (361, 127), 32 near the clipped edge at (5, 341), 39 near (193, 19). Across a row the image slopes up and right. Going up a column it slopes up and left.
- Track lamps 64–71 and scenes 83–86 were individually identifiable. Scene 82, Play 91 and Record 93 were **inconclusive** in the frame. All three switches sent input. The room illumination changed during the combined-lamp pass. The late full-frame clear therefore retained large deltas from the original baseline. The dedicated clearing pass ended within 16 counts of dark.
- The six layout checks use visible changes in selected regions. For example, pad 35 core red rose from 96–98 to 153 after a patch change. Pad 25 rim red rose from 101–102 to 179 on step entry. Pad 24 rim red fell from 158–161 to 84–88 on a mixer edit. An identical Sends redraw changed the per-pad median peak by at most 1.5 counts. These are spot checks. Fast animation, transport lamps and complete pixel or colour equivalence remain unverified.

### Two discrepancies worth preserving

Use **palette Note On with colour zero** to clear. For example, send `96 11 05` then `96 11 00` in hex. The physical unit kept pads 17–19 lit after `80 nn 00` and `86 nn 00`. It cleared them with `90 nn 00` and `96 nn 00`. The browser accepts Note Off as well. This concerns host feedback only. A physical control release still sends Note Off to the host.

The [documented range command](../PROTOCOL.md) turned the browser red. Repeating `F0 47 7F 4E 24 00 08 11 13 01 7F 00 00 00 00 F7` on cable 1 did not visibly light a dark surface or replace green. Mode, cable interpretation and firmware requirements remain open. No startup handshake was sent. The pages use palette messages. The browser keeps its existing protocol behavior.

### Actual gestures, separate from the steady tests

During a 120-second window, Jill generated **524 incoming messages** and the surface returned 1,003 LED messages including initial redraw. C reported zero failed transfers, zero input overflow and zero endpoint errors for that window. Eight additional events arrived after the loop. The live path contained no injected input.

| Cable | Observed |
|---|---|
| 0 | 39 key-on/off pairs at attack velocities 1–120, release zero. Sustain CC 64 at 127 and 0. |
| 1 | All eight relative encoders, 292 CC messages. 76 panel press/release pairs at 127 and 0, covering 19 distinct pads, track buttons 6–7, all five scene switches, Shift, Stop, Play and Record. |

The host logged 80 keyboard and pedal actions, 292 strip edits, 15 launches, 15 transport actions, six route edits, five step edits and one track mix edit. Shift + scene 2 reached Lanes. The silent run preceded the revised K8 mapping. No claim for every physical key, pad press, octave edge or combination. [R09 gesture examples](../fixtures/gestures.json) remain synthetic.

## Attended audio extension

Jill requested real sound, keys, K8 master and simultaneous mic and MIDI capture. She confirmed power and wiring, played the controls and chose the successive increases. Only speaker A sounded. C remained the USB host. B supplied the second mic. The audio test ended before the final silent LED passes.

[Host mix](mix.cjs) → 8 ms packets over 115200 baud → [A preview](audio/sound.cpp). Each 384-frame stereo block was saved directly at 48 kHz. A separate mono preview used six-sample averaging, a high pass, soft limiting, 8-bit transport, a five-block queue and interpolation. The A preview admitted 160 ms tapered strikes separated by at least 16 ms. It changes sustain and fast attacks. The direct mix preserves the full performance. Neither mic fed the speaker.

The two meters started together via GPIO handshake. [The recorder](take.py) verified ordered packets and checksums from both boards. A short silence test confirmed explicit mute and loss of heartbeat. A missing heartbeat stops a board after 50 ms. The active duration was bounded independently on the boards. At 48 kHz each microphone produced 2,160,000 source frames per take. The saved streams contain 360,000 companded samples per mic at 8 kHz. Each 45 s run completed with both board status codes zero.

For the initial 1 kHz qualification, A sent 160 ms bursts, frames 8,640–16,319, separated by silence. H1 values relative to digital full scale are from the central 100 ms. H2 and H3 did not meet the warning criterion. Background and gain variation make these weak signals unsuitable for estimating speaker sensitivity.

| A burst peak dBFS | A mic H1 | B mic H1 |
|---:|---:|---:|
| −72 | −98.37 | −81.11 |
| −68 | −102.42 | −86.02 |
| −64 | −100.22 | −82.54 |
| −60 | −92.92 | −75.27 |

### What changed in the room

| Take | Bench trim reached | Piano presses | Saved MIDI / C count | A, B mic RMS dBFS | A, B mic peak dBFS | Direct peak dBFS |
|---|---:|---:|---:|---:|---:|---:|
| 1 | +0 dB | 27 | 450 / 450 | −77.7, −63.7 | −42.1, −29.1 | −9.20 |
| 2 | +20 dB | 11 | 523 / 523 | −76.8, −67.5 | −50.0, −36.1 | −9.06 |
| 3 | +32 dB | 9 | 683 / 683 | −75.2, −62.2 | −53.2, −37.3 | −7.86 |
| 4 | +52 dB | 0 | 806 / 807 | −65.5, −52.4 | −42.1, −28.2 | −9.89 |

Mic levels use decoded samples after the first 180 ms of startup, before listening gain. They include room sound. Trim is relative to the quiet monitor path. Main started at 88, rising trim was limited to 0.5 dB per 128 ms, and cuts took effect without that ramp. The final take was sequencer playback with K8.

The clearest change begins around **28.0 s in take 4**. Jill identified the speaker itself as overwhelmed. Both mics show an abrupt change while Main was still 127. The first decrement reached the modelled speaker feed at 28.328 s. A second, opposite change appears near 43.7 s. No clipping was evident in the recorded direct mix or either digital mic stream. The traces support the timing. They cannot isolate the driver, amplifier or enclosure, establish damage, or give a safe power rating.

[Offline comparison](compare_audio.py) rebuilt all four direct mixes byte for byte from the logged input batches. Modelled nonzero speaker frames matched the boards at 910,102, 1,055,944, 1,086,894 and 1,216,528. A 256-tap linear response fitted to 29–42 s predicts each differenced mic signal. For take 4, compensating B drift by 0.125 samples per second and fitting a scale per 100 ms window gave these residual RMS percentages. These include noise and modelling error. They are **not THD**.

| Window start | A | B |
|---|---:|---:|
| 27.9 s | 13.5% | 11.0% |
| 28.1 s | 70.7% | 67.5% |
| 28.6 s | 12.2% | 12.1% |
| 43.7 s | 48.7% | 41.3% |

After the test, the source ceiling was reduced by 12 dB to +40 dB, below 10% full-scale peak. This is a build-checked bound for the temporary preview. It has **not** been played again. It changes neither the normal firmware nor the host mixer. Keep the bench silent pending separate assessment.

### Recording limits and privacy

One message at the end of take 4 was counted on C but absent from the log. Its content and exact time are unknown. The previous loop ended with the last PCM request. The revised recorder snapshots the C counter and drains pending messages, including the host queue. The new path was checked offline with a synthetic tail and fault cases. It has not been rerun on hardware.

- [export.py](export.py) creates a stereo 48 kHz WAV, a level-adjusted mic WAV (A left, B right) and a type 1 MIDI file. Port metadata and JSON preserve cable IDs. Times use the earliest arrival offset, in estimated microseconds from capture start. MIDI ticks are 1 ms. The direct WAV pads the last 32 ms in the first take and 24 ms in the others with zero.
- For a private local copy, `python3 hardware/compare_audio.py "$TAKE" 104 --step .10 --drift .125` reproduces the fourth analysis without playback. The trim argument is in half-dB steps. The earlier takes use 0, 40 and 64. Python needs NumPy. The separate `python3 hardware/test_recording.py` uses NumPy, mido and pyserial with synthetic data only.
- [.gitignore](../.gitignore) excludes `.private/`, `build/`, recording formats, performance logs and local listening exports. The server serves only `web/`. No audio, recorded MIDI performance, private listening page or camera image belongs in Git.

## Engineering handoff

The physical scripts are historical tools for an assigned bench. The claim, dated window, stop flags and board identity checks are intentional. The emulator and surface pages never load them. [Probe Hub](../../probe-hub/) supplied the host, descriptor gate, wiring, CMake host fixes and input PIO. The duplex PIO, reference tone and capture safeguards adapt `labs/probe-hub/experiments/r01` at `944f99fd6199415ec589120b974a3ad0fdb3f7d7`. The [SRAM runner](fixture.py) also draws on DSP-VM R12. See the [protocol sources and GridPico credit](../PROTOCOL.md).

Build only, with Pico SDK `bddd20f928ce76142793bef434d4f75f4af6e433` and TinyUSB `dae3f9a366bfcddbf9dcf1b48d7500286a849539` available locally. Neither target is an installable product. Both run from SRAM.

```sh
cmake -S hardware -B build/r20 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DPICO_BOARD=pico -DPICO_TINYUSB_PATH="$TUSB"
cmake --build build/r20
arm-none-eabi-size build/r20/{hub_program,sound}.elf
```

[USB bridge](compare.cpp) uses native bulk OUT 01 and IN 81, the 145-byte configuration for `09e8:004e`, two input cables and restricted cable 1 LED output. It skips unrelated peer interfaces during this temporary run. Some early warm starts failed to respond or find the APC. Incomplete runs were discarded. One initial clearing attempt rejected channel 7 Note Off in the command filter. The final pass explicitly allowed it. Host checks require identity, byte echo and transfer success. The C program times out after 15 seconds of inactivity.

| Stage | SRAM binary bytes | SHA-256 prefix |
|---|---:|---|
| C, first 41 states and live input | 44,196 | `f4ff80afc94fe74f` |
| C, isolated walk | 44,244 | `e3d5c430281eb613` |
| C, final clear and current build | 44,260 | `4cac286f5b4f8c23` |
| A and B, take 4 | 24,096 | `feae37bedd7677c3` |
| A and B, reduced ceiling, build only | 24,016 | `a5e37b85060763de` |

The current C and sound ELFs respectively reserve 19,112 and 36,600 bytes of BSS. This is the existing RP2040 harness, with no external RAM. The [bench handback](../../environment/BENCH.md) used probe `E6625887D3712437`, profile `1.0-bench-6584c859e5bb`. Jill reset only the separate Studio Zero after discovery stopped. Final C inventory showed both hubs, the audio adapter, Studio and APC. A `5044187888936B1C`, B `50447350C057631C` and C `5044187858B16B0C` each matched all 49,152 bytes of the installed `01604f693d9d` image. All heartbeats advanced, PIO0 and audio outputs were idle, UART bridges were disabled and the probe was idle on slot 0 with no pending work. C UART errors rose from two to four during early startup with zero overflow. A and B diagnostics stayed unchanged. No flash, SD, wiring or probe registry changes.
