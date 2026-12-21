# R25 · Afterimage A/B

[**Hear the swap in 11 seconds**](evidence/Glass-Felt.mp3) · [Event frames](evidence/events.csv) · [PCM comparison and WAV hashes](evidence/comparison.json) · [Timings](evidence/timing.json)

**Same hands, different keys.** A and B start on Felt. At the third downbeat, A turns to Glass and B stays on Felt. Listen for the upper ring on C5, then the answering echo across the stereo field. The short clip plays the same passage twice, Glass first and Felt at 5.70 s.

Run `make r25-pack` in `labs/sequencer`. Open **`build/r25/Afterimage-AB.html`** locally. Choose **Enable sound**, then **Loop bars 3–4**, press **Play**, and use **A** and **B** without losing your place. Try **Keys** and **Effects** separately. Choose a file from the menu to save a full-length WAV of the selected version. Rendering needs no network. Only Play enables preview.

| Output in `build/r25/` | What to use |
| --- | --- |
| `Afterimage.zip` | Player, short clip, both full mixes, 12 stems, project, two editable takes and evidence |
| `native/A-Glass/` and `native/B-Felt/` | Original and edited versions rendered in C++ |
| `wasm/A-Glass/` and `wasm/B-Felt/` | Same 14 files rendered independently in WebAssembly |
| `Glass-Felt.wav` and `Glass-Felt.mp3` | Two excerpts covering [168000, 422400), 10 ms edge fades and a 400 ms gap |

For a DAW, start all six stems together at zero, stereo, unity gain. Mute `mix.wav`. **keys-a** and **keys-b** are the dry outputs before and after the bus change in *each* version. **room** and **echo** isolate the two wet returns. **bass** and **bell** are independent. The decoded stems sum to the signed 16-bit mix exactly. No normalization, dither or limiter. An overrange sample fails the render.

## One edit in a captured performance

[Start](../r24/fixtures/start.json) + [take](../r24/fixtures/take.csv) come from `afterimage-1`, `labs/sequencer` commit `7fff1c25ea95e6689f993d9ab2542e52cf443982`. [prepare.py](prepare.py) verifies both SHA-256 digests and the [R24 reference](../r24/fixtures/trace.csv). It binds the project and literal events to the same C++ `Rack` and `Take` used by R24. Only the two inputs feed the renderer. The reference trace is an independent test oracle.

| Relative frame at 48,000 Hz | In both versions unless noted |
| ---: | --- |
| 0 | Three pre-existing voices. The pedal goes down. The two D3 releases retain their individual identities and the pedal holds them through frame 118000. |
| 168000 | A minor chord and bass lead into the change. |
| **192000** | IDs 12–19 in order. Tempo 100 BPM, **slot 1 selects Glass 11 in A or Felt 10 in B**, Echo, group B, Sweep, MIDI Program Change 42 to guest B, CC74 and C5. Already ringing voices keep their program. |
| 212417 | APC CC1 112 drives pan to 7638. The next score write retakes it at 220800. |
| 249600 | Sweep to centre, D2 release, E4 attack. |
| 864023 | C4 is still held at the end. No invented note-off. |

The only edit is `Take::update` on **row 13**, changing `value` from 11 to 10. The guest Program Change is separate. The two MIDI guests keep receiving their messages without adding duplicate audio voices. The ZIP includes the literal edit as `B-Felt/take.csv`.

**Offline rewind is explicit.** Restore the project for every pass. Age the three saved voices for 96000, 12000 and 4033 frames from their absolute `onFrame` values under the saved controls. Then visit [0, 883200), absolute [96000, 979200), by relative frame and ID. Apply every event before generating its frame. `scoreTick` is provenance at 2,880,000 ticks per quarter. The tempo cue changes the delay period. It never retimes the take. The captured gate ends and MIDI echoes already exist.

This path has no live player, seek, chase, panic or clock. The browser scrubs and loops two completed PCM buffers. [Live jumps](../fixtures/r03/README.md) still skip events and leave the actual state alone. The WAVs cover exactly eight bars, with 5 ms file-edge gain ramps and no appended tail or reset.

## What was measured

| 18.4 s render | Native C++ | WebAssembly in Node | FFmpeg loudness | True peak |
| --- | ---: | ---: | ---: | ---: |
| A · Glass | 42.357 ms · 434× | 60.494 ms · 304× | −18.7 LUFS | −2.9 dBTP |
| B · Felt | 35.156 ms · 523× | 48.874 ms · 376× | −18.6 LUFS | −2.9 dBTP |

- **Zero event-frame error** against all 60 R24 replay rows in each pass. Native and WASM produced identical trace fields, identical WAVs and zero peak and RMS difference across 12,364,800 PCM words per version. Repeats and 1, 48, 127, 512 and 4096-frame pulls agree, including partial last blocks.
- **A versus B** first differs at 192000, then in Echo at 213602. The full stereo mixes differ in 1,381,399 samples, peak 12999 and RMS 994.078 integer units. Keys A, Room, Bass and Bell cancel exactly. In [events.csv](evidence/events.csv), `type` is −1 for MIDI or 0–4 for tempo, instrument, effect, route and parameter. `valueB` and `slotB` are B's only differing fields. `held` counts physical key states at the tap, `ringing` includes sustained keys and excludes release tails.
- **Timing** is the median of five 512-frame passes after a baseline on the recorded x64 host. Each native run uses a fresh process. Times include loading, aging, rendering and copying to memory. Build, process startup, WASM instantiation and file work are excluded. WAV validation and writing took another 59–76 ms per set. Host load, JIT warmup and filesystem caching vary. The page measures its own two renders.
- **Capacity** is 16 voices and 24,000 frames of stereo delay. The renderer including 4096 frames of scratch occupies 364,784 bytes native and 364,752 in WASM. The host retains 24,729,600 bytes per take for all pairs. Even one retained take exceeds 8 MiB. A smaller host can drain blocks sequentially. This round has no Pico timing, SRAM placement, PSRAM, flash or SD measurements.

## What the recording leaves open

The project names instruments and effects but contains no voice phase, effect memory or recorded sound. [sound.hpp](sound.hpp) supplies **offline reference sounds**. Phase starts at zero on each saved onset. Effect memory starts empty before the oldest held voice. Earlier released voices and unknown room tails cannot be recovered. The reference uses the fundamental and variable octave of the local [Glass example](../../dsp-vm/examples/ensemble.rack), a ringing upper partial, a softer two-string Felt, bass and bell. Room decays across the switch. Echo is a dotted eighth with cross-feedback. [Sweep](../r24/rack.hpp) uses R05's 240-frame interpolation from the last rendered value. These are choices for listening to the score. No physical listening test or device capture took place.

The printed result uses shared rounded pitch and sine tables, explicit initial state, fixed evaluation order and floating point with contraction and fast math off. There is no random source, device clock, external input or file lookup during synthesis. A different program implementation, unrecorded processor state, random seed, alternate math settings or an external sample library could change the PCM. Preview resampling, gain transitions and MP3 encoding are outside the comparison.

## Reproduce

Use Python 3, a C++17 compiler, Emscripten, Node, Playwright with Chromium and FFmpeg. The Makefile accepts `EMS` and `PY_BROWSER` overrides. All browser tests replace the playback device with an offline memory sink before opening the file.

```sh
cd labs/sequencer
make test r24-trace
make r25-sanitize
make r25-pack
ffmpeg -nostdin -hide_banner -i build/r25/native/A-Glass/mix.wav -af ebur128=peak=true -f null -
ffmpeg -nostdin -hide_banner -i build/r25/native/B-Felt/mix.wav -af ebur128=peak=true -f null -
```

`make r25-trace` runs just the native and Node comparison and writes both sets of WAVs. `make r25` adds the self-contained page, 14 Chromium download hashes and an in-memory A/B switch across a loop wrap. `make r25-pack` also decodes and sums the files, creates the clip and checks the ZIP. Repeated checks verify the committed event and sample evidence and put fresh timing figures under `build/r25/`.
