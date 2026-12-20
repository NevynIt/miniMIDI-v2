# Live sampled instruments · R12

See the [R14 SD streaming measurements](r14/README.md) for a 278 MB palette, live chords through Ember, a 112 KiB PCM budget and the planned PSRAM comparison.

## Play in DSP Lab

[**Open the sampler**](https://ai.dweomyr.it/minimidi/dsp-vm/sampler.html) or choose **Play the sampler** in the gallery. The built page is `dsp-vm/sampler.html`. Audio starts only with a note or **Play a phrase**. Tap several keys, slide between them, or use **A S D F G H J K**. **Space** holds the pedal. **Stop** clears voices and queued audio.

| Try | What to watch |
|---|---|
| Cloud Keys · PCM16 SoundFont | Play a chord and toggle Ember FX. The scope shows the output of the C++ sampler and its optional Fixed16 VM effect. |
| Glass Bells · loose Decent Sampler preset | Strike C4 at velocity 79 and 80. The source changes from Soft.wav to Bright.wav. **Play a phrase** repeats a figure at 65 and 112. |
| Play your own files | Select a local SF2 or a folder with a .dspreset and WAVs. Files stay local. Use the program selector for multiple playable presets. |

[The page](../web/sampler.js) generates original demo files in memory, uses [mMedia’s indexer](../../mmedia/src/indexer.js) and answers the player's random reads with bounded file slices. The SoundFont index takes 130 bytes. The two-layer Decent Sampler index takes 229. The page uses eight voices and accepts indexes up to 1 MiB. Expect a scan on opening a large library. The browser schedules 512-frame chunks of 48 kHz stereo. The engine renders eight 64-frame blocks per chunk. Browse the format limits below.

[WASM](wasm.cpp) and [Pico](pico/stream.hpp) both instantiate [samples::Instrument](instrument.hpp). The gallery compiles the player from source during `tools/web.sh`. The two shared JavaScript modules and player binary live in the same versioned asset directory as the page code. Only those modules, generated tones and the engine are needed.

Run `bash sampler/check.sh` after the DSP web build. To check a [clean gallery](../../../docs/showcase/README.md#build-and-preview) use the following from the root of the archive.

```sh
/opt/browser-venv/bin/python labs/dsp-vm/tests/showcase_sampler.py build/site
```

The test substitutes an OfflineAudioContext before opening the gallery. It verifies the actual module bytes against the freshly compiled binary, inspects native counters, and renders PCM without a playback device. On 19 December 2026 both formats produced nonzero output, two attacks, two pedal releases, two peak voices and zero starved or clipped samples. The test also imports generated local files, switches presets, checks the phrase and Ember controls, stops on blur, and returns via the logo. The 25,309-byte module tested had SHA-256 `3ed230a55d0617228f06e903954534a24823b3cb8a2cd8fa6089512af03be1b1`.

## Build a set in mMedia

**[Try mMedia](https://ai.dweomyr.it/minimidi/mmedia/) · [Physical results and target estimates](RESULTS.md) · [Bench procedure](pico/README.md)**

Choose **Play demo**, close the normal instrument player and select **Prepare for miniMIDI → Prepare**. Play the keys, try **Ember FX** or connect a MIDI keyboard. Add two sounds to a set, save it and reopen the `.mmi` from the same library. Program Change 0 and 1 choose the two instruments. For your own files use **Open folder** and choose `miniMIDI` or `Samples`. All keys are included by default.

```text
 mMedia                       when the set loads                 while playing
 SF2 ─────────┐               check files and ranges             MIDI key + velocity
 XML + WAV ───┴──► .mmi ────► bind card extents in RAM           ↓
 original PCM ──────────────► cache every region's start ──► native sample voices
                              refill active tails from SD        ↓
                                                        stereo DSP-VM Ember → USB
```

A musician can change their mind on every note. The live cache takes the index and a memory budget. It receives no score or list of upcoming keys. **Every indexed region gets a short attack** in the live profile up to 128 regions, including takes, releases, layers and inactive programs. The starts share a fixed part of the PCM arena by source rate and frame size. The final USB profile dedicates 62 KiB to starts and 50 KiB to streaming. That buys roughly equal time at root pitch. Higher pitches consume it faster. Larger sets can run on demand with cold-start risk. All state is temporary. Object Store can take over memory placement and media lifetime later.

After a strike, the first missing page due soonest gets the next read. The decision uses the pitch and position of voices already playing. Storage work runs outside the audio callback. A missing frame contributes silence for that voice, advances the playhead and increments counters. Refill never exposes a partially read sector. A failed board read silences the USB player until reloading. The separate known-cue benchmark is an experimental control.

## The instrument

- [player.hpp](player.hpp) selects by key, velocity and trigger, retains layers and tracks per-key round robin and seeded random takes. It uses 16.16 playback position increments, linear stereo interpolation, forward continuous and sustain loops, a linear envelope, CC64 and per-note release ownership. A new strike on the same key releases the previous down note. MIDI channels share the instrument. A held voice keeps its program when Program Change arrives.
- Up to 16 layers can sound. A voice is one decoded region, so the two linked mono sides of a SoundFont piano can consume two voices. Interleaved stereo WAV uses one. At the limit the allocator retires released voices first, then the oldest. Whole-note mode keeps matching layers together. Layer mode permits thinning. A configurable source budget in decimal kB/s adds the active streams’ estimated PCM demand at their actual pitch. It can retire tails early. One heavy incoming note can exceed that target by itself.
- [instrument.hpp](instrument.hpp) routes stereo through two instances of the existing [Ember program](../studio/ember.dsp) in the Fixed16 VM. [freeze.cpp](freeze.cpp) assembles the effect on the host. The sampler itself is a native instrument. It has no new VM opcode. The optional digital USB fixture uses 48 kHz stereo PCM16 IN, MIDI Program Change, notes, sustain, CC74 for heat, CC71 for tone, CC7 for level and CC91 for Ember bypass. The browser has an explicit bypass switch.
- [mMedia](https://ai.dweomyr.it/minimidi/mmedia/) owns the indexer, editing and export on the `labs/mmedia` branch. Its browser runs the same C++ instrument through [wasm.cpp](wasm.cpp) with on-demand reads. Web Audio schedules small buffers ahead. Browser timing is independent of the physical SD and USB tests.

## Portable index and local binding

The 32-byte little-endian MMI1 header carries length, CRC32 of the payload starting at byte 12, table counts, region stride and string offset. File rows (12 bytes) carry length, CRC32 and relative path offset. Preset rows (12 bytes) store bank, program, first region, count and title offset. Each 48-byte region names a source by file index, byte offset and frame count, with format, rate, loop interval, key and velocity bounds, root, tuning, gain, pan, envelope, trigger and alternation fields. String offsets refer to NUL-terminated UTF-8. Frame ends are exclusive. See the [loader](player.hpp) and mMedia's `src/indexer.js` together.

A directory move that preserves relative layout is fine. Preparation reads metadata by range and fingerprints originals in 64 KiB chunks. Reopening checks the original sizes and CRCs. The browser exports metadata only. Treat the index as private because it contains filenames. CRCs detect accidental changes.

On A, [stream.hpp](pico/stream.hpp) verifies each source, walks its allocation chain once with read-only FatFs and binds the ranges to physical sectors for that mount. Neither a browser index nor a VM program supplies LBAs. Performance reads go directly to SPI, including requests split across extents. A different card, remount or external writer invalidates the assumption of immutability. Reload before playing again. No concurrent writable USB mount or hot swap. The RAM fixture repeats verification on each fresh load and keeps the map across program changes. The measured startup cost makes persisting a verified map a useful future install optimization.

## Supported material

Use PCM16 [SoundFont 2](https://www.polyphone.io/doc/files/sf_specifications_v2.04.pdf) with resolved preset/instrument bags, or loose [Decent Sampler XML](https://decentsampler-developers-guide.readthedocs.io/en/latest/the-groups-element.html) with PCM16/24 mono or stereo WAV. The mixer retains the upper 16 bits of 24-bit input. Unsupported generators, invalid loops and omitted effects can produce warnings. SF3, compressed or proprietary containers, AIFF, custom UI, modulation graphs and scripts are outside this renderer. Envelope shapes, filtering, gain and articulations can differ from desktop instruments. The tests include synthetic sources and private real libraries. No sound library is redistributed.

## Rebuild and verify

Run in `labs/dsp-vm` with C++20, CMake, Ninja, Emscripten and optionally the Arm compiler.

```sh
bash sampler/build.sh
bash sampler/check.sh
# With the matching mMedia checkout, also regenerate its WASM module.
export MMEDIA=/workspace/labs/mmedia/labs/mmedia
bash sampler/build.sh "$MMEDIA"
(cd "$MMEDIA" && npm run build && npm run snapshot && PLAYWRIGHT_BROWSERS_PATH=0 npm test)
```

The check script runs sanitized native tests, builds the host cache model and sizes the Arm player when the compiler is available. To reproduce the independent tone comparison, use a local Playwright Python environment with Chromium and extract `js-synthesizer` under the ignored build directory.

```sh
mkdir -p build-sampler/fluid
(cd build-sampler/fluid && tar -xzf "$(npm pack --silent --ignore-scripts js-synthesizer@1.11.0)")
python3 sampler/tests/reference.py
```

No hardware is touched by those commands. The separate [fixture instructions](pico/README.md) require a current assignment and the matching harness.
